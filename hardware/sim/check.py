#!/usr/bin/env python3
"""Check IOAC's own circuit against expect.toml: tolerance arithmetic, SPICE cases and mutations.

The bench is built from the netlist kicad-cli exports from the real schematic, so it cannot
drift from the board: every part outside the core sheet is in every deck, with its own value
and nets. The models in models/parts.lib are stand-ins I wrote from the datasheets, not the
makers' models; each says which figures it carries.

- [wiring]: the pins whose nets the README's tables give to the firmware.
- [tolerance]: the worst case (sum) and the root sum of squares of the datasheet limits, for the
  voltage input, the current input and the analog output.
- [[case]]: one ngspice run. `set` overrides a source ("node" = value, or a PWL string, or
  "open"), `load` adds parts, `switches` closes SW1, `param` sets model parameters.
- [[mutation]]: one deliberate fault in the netlist. Each must make at least one check fail,
  or the bench would not have seen that fault on the board.

Usage: python3 hardware/sim/check.py              (needs kicad-cli and ngspice on PATH)
       python3 hardware/sim/check.py --mutate     (also run the mutations)
       python3 hardware/sim/check.py --deck [--mutate]  (write build/sim/all.cir and stop)
       python3 hardware/sim/check.py --log [--mutate]   (judge build/sim/all.log)
"""

from __future__ import annotations

import copy
import math
import re
import subprocess
import sys
import tomllib
import xml.etree.ElementTree as ET
from pathlib import Path

SIM = Path(__file__).resolve().parent
REPO = SIM.parents[1]
BUILD = REPO / "build" / "sim"
SUFFIX = {"M": 1e6, "k": 1e3, "R": 1.0, "u": 1e-6, "n": 1e-9, "p": 1e-12, "": 1.0}


def number(text: str) -> float:
    m = re.match(r"([0-9.]+)\s*([MkRunp]?)", text)
    if not m:
        raise ValueError(f"no number in {text!r}")
    return float(m.group(1)) * SUFFIX[m.group(2)]


def netlist() -> tuple[dict, dict]:
    """ref -> value and (ref, pin) -> net, without the core sheet's parts."""
    xml = BUILD / "real.xml"
    if not xml.exists():
        BUILD.mkdir(parents=True, exist_ok=True)
        subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadxml", "-o", str(xml),
                        str(REPO / "hardware" / "BREAD_Slice.kicad_sch")], check=True)
    root = ET.parse(xml).getroot()
    parts = {c.get("ref"): c.findtext("value") for c in root.iter("comp")
             if c.find("sheetpath").get("names") != "/slice_template/"}
    pins = {(p.get("ref"), p.get("pin")): n.get("name") for n in root.iter("net") for p in n.iter("node")
            if p.get("ref") in parts or p.get("ref") == "A1"}
    return parts, pins


def node(net: str) -> str:
    if net == "GND":
        return "0"
    net = re.sub(r"^\+", "p", net.lower().strip("/"))
    net = re.sub(r"-$", "m", re.sub(r"\+$", "p", net))
    net = re.sub(r"[^a-z0-9]+", "_", net).strip("_")
    return "n" + net if net[0].isdigit() else net


def elements(parts: dict, pins: dict, closed: list[int], prm: dict) -> list[str]:
    out = []
    for ref, value in sorted(parts.items()):
        n = lambda p: node(pins.get((ref, str(p)), f"nc_{ref}_{p}"))  # noqa: E731
        kind = re.match(r"[A-Z]+", ref).group(0)
        if value == "OPEN" or kind in ("J", "JP", "H"):
            continue
        if kind == "R":
            out.append(f"R{ref} {n(1)} {n(2)} {number(value):g}")
        elif kind == "C":
            out.append(f"C{ref} {n(1)} {n(2)} {number(value):g}")
        elif kind == "F":
            out.append(f"R{ref} {n(1)} {n(2)} {prm['r_ptc']}")
        elif kind == "D" and value == "SMBJ30CA":
            out.append(f"X{ref} {n(1)} {n(2)} SMBJ30CA")
        elif kind == "D" and value == "BAV99":  # 1 anode, 2 cathode, 3 the middle
            out += [f"D{ref}a {n(1)} {n(3)} BAV99", f"D{ref}b {n(3)} {n(2)} BAV99"]
        elif kind == "D":  # pin 1 cathode, pin 2 anode
            out.append(f"D{ref} {n(2)} {n(1)} {value}")
            if value == "B340A":  # its leakage, at the sheet's 0.5 mA from 24 V up
                out.append(f"R{ref} {n(1)} {n(2)} 48k")
        elif kind == "Q" and value == "NDT3055L":  # gate, drain, source
            out.append(f"M{ref} {n(2)} {n(1)} {n(3)} NDT3055L")
        elif kind == "Q":  # base, emitter, collector
            out.append(f"Q{ref} {n(3)} {n(1)} {n(2)} MMBT3904")
        elif kind == "SW":
            out += [f"R{ref}_{k} {n(k)} {n(9 - k)} {0.1 if k in closed else '1T'}" for k in range(1, 5)]
        elif value == "MCP6004":
            out += [f"X{ref}{o} {n(i)} {n(m)} {n(4)} {n(11)} {n(o)} MCP6004" for i, m, o in ((3, 2, 1), (5, 6, 7), (10, 9, 8), (12, 13, 14))]
        elif value == "TLV9302":
            out += [f"X{ref}{o} {n(i)} {n(m)} {n(8)} {n(4)} {n(o)} TLV9302 ro={prm['ro']}" for i, m, o in ((3, 2, 1), (5, 6, 7))]
        elif value == "ADS7844E":
            out += [f"X{ref}{k} {n(k)} {n(12)} ADCIN" for k in range(1, 9)] + [f"I{ref} {n(11)} 0 DC 100u"]
        elif value == "MCP4922":
            out += [f"X{ref}a {n(13)} {n(9)} {n(1)} {n(14)} {n(4)} {n(8)} DACH code={prm['code1']} roff={prm['dac_roff']}", f"X{ref}b {n(11)} {n(9)} {n(1)} {n(10)} {n(4)} {n(8)} DACH code={prm['code2']} roff={prm['dac_roff']}"]
        elif value == "LM4040A41":
            out.append(f"X{ref} {n(1)} {n(2)} LM4040")
        elif value == "74LVC1G17":
            out.append(f"X{ref} {n(2)} {n(5)} {n(4)} SCHMITT")
        elif value == "74HC08":
            out += [f"X{ref}{o} {n(a)} {n(b)} {n(14)} {n(o)} AND2" for a, b, o in ((1, 2, 3), (4, 5, 6), (9, 10, 8), (12, 13, 11))]
        elif value == "NCV8402AD":
            out += [f"X{ref}a {n(7)} {n(2)} {n(1)} NCV8402", f"X{ref}b {n(5)} {n(4)} {n(3)} NCV8402"]
        elif value == "TCMT1109":
            out.append(f"X{ref} {n(1)} {n(2)} {n(4)} {n(3)} OPTO ctr={prm['ctr']}")
        else:
            raise SystemExit(f"error: no model for {ref} = {value}")
    return out


def deck(name: str, spec: dict, case: dict, parts: dict, pins: dict) -> str:
    prm = {**spec["param"], **case.get("param", {})}
    lines = [f"* IOAC, {name}", f".include {SIM / 'models' / 'parts.lib'}", ".options gmin=1e-13 abstol=1e-11 reltol=1e-4 itl1=500 itl4=100",
             f".temp {case.get('temp', 25)}"]
    lines += elements(parts, pins, case.get("switches", []), prm)
    for net, val in {**spec["source"], **case.get("set", {})}.items():
        n = node(net)
        if val == "open":
            lines.append(f"Ropen_{n} {n} 0 10G")
        elif isinstance(val, str) and val.startswith("I "):  # a current driven into the node
            lines.append(f"I{n} 0 {n} DC {val[2:]}")
        else:
            lines += [f"V{n} src_{n} 0 {val if isinstance(val, str) else f'DC {val}'}", f"Rsrc_{n} src_{n} {n} 0.01"]
    lines += case.get("load", [])
    # a path to ground for every node that only a part's pin reaches
    lines += [f"Rn{i} {n} 0 1T" for i, n in enumerate(sorted({node(v) for v in pins.values()} - {"0"}))]
    ctl = []
    if "tran" in case:
        lines.append(f".tran {case['tran']}")
    else:
        lines.append(".op")
    ctl.append("run")
    for m in case["measure"]:
        if "meas" in m:
            ctl += [f"meas tran {m['name']} {m['meas']}"]
        else:
            ctl += [f"let {m['name']} = {m['expr']}", f"print {m['name']}"]
    return "\n".join(lines + [".end", ""]), ctl


# ---- arithmetic
def tolerance(spec: dict, parts: dict) -> list[tuple[str, float, dict]]:
    t = spec["tolerance"]
    val = {r: 1e12 if v == "OPEN" else number(v) for r, v in parts.items() if re.match(r"[RC]\d", r)}
    res = []

    def budget(fn, limits: dict, span: float, drift: dict) -> dict:
        base = fn({})
        parts_ = [abs(fn({k: d}) - base) / span * 100 for k, d in limits.items()]
        warm = [abs(fn({k: d * t["warm"]}) - base) / span * 100 for k, d in drift.items()]
        return {"worst": sum(parts_), "rss": math.sqrt(sum(x * x for x in parts_)), "warm": sum(parts_) + sum(warm)}

    ppm, rppm = t["ref_tempco"], t["resistor_tempco"]

    p, vref, lsb = t["resistor"], t["vref"], t["vref"] / 4096
    adc = {"inl": t["adc_inl"] * lsb, "zero": t["adc_offset"] * lsb, "gain": t["adc_gain"] * lsb, "leak": 0.0}

    def ai_v(d: dict) -> float:  # what the firmware reads back, in volts at the terminal, at +10 V
        r = lambda k: val[k] * (1 + d.get(k, 0))  # noqa: E731
        ref = vref * (1 + d.get("ref", 0))
        g = 1 / r("R11") + 1 / r("R12") + 1 / r("R13")
        s = (10 / r("R11") + ref / r("R12")) / g + d.get("vos", 0) + d.get("inl", 0) + d.get("zero", 0) + d.get("gain", 0) + d.get("cmrr", 0) * (10 / r("R11") + ref / r("R12")) / g
        g0 = 1 / val["R11"] + 1 / val["R12"] + 1 / val["R13"]
        return (s * vref / ref - vref / val["R12"] / g0) * g0 * val["R11"]

    b = budget(ai_v, {"R11": p, "R12": p, "R13": p, "ref": t["ref"], "vos": t["mcp6004_vos"], "cmrr": t["mcp6004_cmrr"], **{k: adc[k] for k in ("inl", "zero", "gain")}}, 20,
               {"R11": rppm, "R12": rppm, "R13": rppm, "ref": ppm, "vos": t["mcp6004_drift"]})
    res.append(("voltage input at +10 V, % of 20 V", ai_v({}), {**b, "want": 10.0}))

    def ai_i(d: dict) -> float:  # mA, at 20 mA
        s = 20e-3 * val["R15"] * (1 + d.get("R15", 0)) + t["adc_leak"] * val["R18"] * d.get("leak", 0) + d.get("inl", 0) + d.get("zero", 0) + d.get("gain", 0) + t["loop_leak"] * val["R15"] * d.get("limiter", 0)
        return s / (1 + d.get("ref", 0)) / val["R15"] * 1e3

    b = budget(ai_i, {"R15": p, "ref": t["ref"], "leak": 1.0, "limiter": 1.0, **{k: adc[k] for k in ("inl", "zero", "gain")}}, 16, {"R15": rppm, "ref": ppm})
    res.append(("current input at 20 mA, % of 16 mA", ai_i({}), {**b, "want": 20.0}))

    def ao(d: dict) -> float:  # V, for a code that asks for 10 V
        code = 10 / (vref * (1 + val["R62"] / val["R63"]))
        v = vref * (1 + d.get("ref", 0)) * code * (1 + d.get("dac_gain", 0)) + d.get("dac_off", 0) * vref + d.get("dac_inl", 0) * lsb + d.get("vos", 0)
        return v * (1 + val["R62"] * (1 + d.get("R62", 0)) / (val["R63"] * (1 + d.get("R63", 0))))

    lim = {"R62": p, "R63": p, "ref": t["ref"], "vos": t["tlv9302_vos"]}
    b = budget(ao, {**lim, "dac_gain": t["dac_gain_max"], "dac_off": t["dac_offset_max"], "dac_inl": t["dac_inl_max"]}, 10,
               {"R62": rppm, "R63": rppm, "ref": ppm, "vos": t["tlv9302_drift"]})
    typ = budget(ao, {**lim, "dac_gain": t["dac_gain_typ"], "dac_off": t["dac_offset_typ"], "dac_inl": t["dac_inl_typ"]}, 10, {})
    res.append(("analog output at 10 V, % of 10 V", ao({}), {**b, "rss": typ["rss"], "want": 10.0}))
    return res


def judge(m: dict, value: float) -> tuple[bool, str]:
    ok, text = True, []
    if "expect" in m:
        tol = m.get("atol", abs(m["expect"]) * m.get("rtol", 0))
        ok &= abs(value - m["expect"]) <= tol
        text.append(f"{m['expect']:g} +- {tol:.3g}")
    if "min" in m:
        ok &= value >= m["min"]
        text.append(f">= {m['min']:g}")
    if "max" in m:
        ok &= value <= m["max"]
        text.append(f"<= {m['max']:g}")
    return ok, ", ".join(text)


def mutate(mut: dict, parts: dict, pins: dict) -> tuple[dict, dict]:
    parts, pins = copy.deepcopy(parts), dict(pins)
    before = (dict(parts), dict(pins))
    for r, v in mut.get("value", {}).items():
        parts[r] = v
    for r, a, b in mut.get("swap", []):
        pins[(r, a)], pins[(r, b)] = pins[(r, b)], pins[(r, a)]
    for r, p, net in mut.get("move", []):
        pins[(r, p)] = net
    if (parts, pins) == before:
        raise SystemExit(f"error: mutation {mut['name']} changes nothing")
    return parts, pins


def main() -> int:
    args = set(sys.argv[1:])
    spec = tomllib.loads((SIM / "expect.toml").read_text(encoding="utf-8"))
    parts, pins = netlist()
    boards = [("board", parts, pins)]
    if "--mutate" in args:
        boards += [(m["name"], *mutate(m, parts, pins)) for m in spec["mutation"]]
    if "--log" not in args:
        BUILD.mkdir(parents=True, exist_ok=True)
        master = ["* every case of every board", ".control", "set noaskquit", "set nomoremode"]
        for bname, bp, bn in boards:
            for case in spec["case"]:
                path = BUILD / f"{bname}__{case['name']}.cir"
                text, ctl = deck(f"{bname}/{case['name']}", spec, case, bp, bn)
                path.write_text(text, encoding="utf-8")
                master += [f"echo @@ {bname} {case['name']}", f"source {path}", *ctl, "destroy all", "remcirc"]
        (BUILD / "all.cir").write_text("\n".join(master + ["quit 0", ".endc", ".end", ""]), encoding="utf-8")
        if "--deck" in args:
            print(f"wrote {len(boards) * len(spec['case'])} decks and {BUILD / 'all.cir'}")
            return 0
        with open(BUILD / "all.log", "w", encoding="utf-8") as log:
            subprocess.run(["ngspice", "-b", str(BUILD / "all.cir")], stdout=log, stderr=subprocess.STDOUT, check=False)
    log = (BUILD / "all.log").read_text(encoding="utf-8", errors="replace")
    blocks = {tuple(b.split("\n", 1)[0].split()): b for b in re.split(r"^@@ ", log, flags=re.M)[1:]}
    bad = 0
    for bname, bp, bn in boards:
        fails = []
        for title, nominal, b in tolerance(spec, bp):
            lim = spec["tolerance"]["limit"][title.split(" at ")[0]]
            ok = b["worst"] <= lim["worst"] and b["warm"] <= lim["warm"] and b["rss"] <= lim["rss"] and abs(nominal - b["want"]) <= lim["nominal"]
            if bname == "board":
                print(f"{'ok  ' if ok else 'FAIL'} {title}: nominal {nominal:.4f}, worst {b['worst']:.2f} (<= {lim['worst']}), rss {b['rss']:.2f} (<= {lim['rss']}), worst 25 K away {b['warm']:.2f} (<= {lim['warm']})")
            if not ok:
                fails.append(title)
        wrong = [f"{p} on {bn.get(tuple(p.split('.')))}, not {net}" for p, net in spec["wiring"].items() if bn.get(tuple(p.split("."))) != net]
        if bname == "board":
            print(f"{'FAIL' if wrong else 'ok  '} wiring: {len(spec['wiring'])} pins against the README's tables {wrong or ''}")
        fails += [f"wiring {w}" for w in wrong]
        for case in spec["case"]:
            block = blocks.get((bname, case["name"]), "")
            for m in case["measure"]:
                f = re.search(rf"^{m['name'].lower()}\s*=\s*([-+0-9.eE]+)", block, re.M | re.I)
                value = float(f.group(1)) if f else float("nan")
                ok, text = judge(m, value) if f else (False, "no value: the run failed")
                if bname == "board":
                    print(f"{'ok  ' if ok else 'FAIL'} {case['name']}/{m['name']} = {value:.5g} ({text}) {m.get('note', '')}")
                if not ok:
                    fails.append(f"{case['name']}/{m['name']}")
        if bname == "board":
            bad += len(fails)
            print(f"board: {len(fails)} checks failed")
        else:
            print(f"{'ok  ' if fails else 'MISSED'} mutation {bname}: {len(fails)} checks fail, first {fails[:2]}")
            bad += not fails
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
