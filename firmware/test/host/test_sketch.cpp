// The bench sketch against a model of the board: the stop gates the DAC's shutdown pin, its
// clock and the digital outputs, as U8 does; the DAC keeps what it was sent; the ADC answers
// by its datasheet's channel table; and A6 has a sampling capacitor.
#include <Arduino.h>
#include "check.h"
#include "../../src/main.cpp"

static const int STOP = 2, EN = 8, DO1 = A1, DO2 = A0;

// ---- The DAC (MCP4922)
static uint16_t dac[2] = {4000, 4000}; // not known after power-up: the worst
static uint16_t shift;
static int bits;
static int dacWords, dacBad; // latched, and those that are not 1x, unbuffered, active
static bool sawWake;        // it was sent a code above 0 with AO_EN LOW
static bool sawVolts;        // an analog output was not at 0 V
static int volts(int ch) { return hostLevel[EN] == HIGH && hostLevel[STOP] == HIGH ? dac[ch] : 0; }
static bool digital(int pin) { return hostLevel[pin] == HIGH && hostLevel[STOP] == HIGH; }
static bool sawDigital;
static void look()
{
    sawVolts |= volts(0) || volts(1);
    sawDigital |= digital(DO1) || digital(DO2);
}

// ---- The ADC (ADS7844): 24 clocks, the code after one more bit
static uint16_t analogIn[8];
static int adcByte;
static uint32_t adcAnswer;
static void (*onSpi)() = nullptr;
static uint8_t spi(uint8_t out)
{
    CHECK(hostSpiClock == 1000000);
    if (onSpi)
        onSpi();
    if (hostLevel[9] == LOW)
    {
        if (hostLevel[STOP] == HIGH) // U8 passes the clock
        {
            shift = shift << 8 | out;
            bits += 8;
        }
        return 0xFF;
    }
    CHECK(hostLevel[10] == LOW);
    if (adcByte++ == 0)
    {
        CHECK((out & 0x87) == 0x84); // start, single-ended, power down between
        const int table[8] = {0, 2, 4, 6, 1, 3, 5, 7}; // by A2 A1 A0
        adcAnswer = (uint32_t)analogIn[table[out >> 4 & 7]] << 3;
        return 0;
    }
    return adcByte == 2 ? adcAnswer >> 8 : adcAnswer & 0xFF;
}
static bool startLevels = true;
static void onPin(uint8_t pin, int level, int mode)
{
    if (pin == 9 && mode == OUTPUT)
    {
        if (level == LOW)
            bits = 0;
        else if (bits == 16)
        {
            dac[shift >> 15] = shift & 0xFFF;
            dacBad += (shift & 0x7000) != 0x3000;
            dacWords++;
            sawWake |= dac[shift >> 15] && hostLevel[EN] == LOW;
        }
    }
    if (pin == 10)
        adcByte = 0;
    CHECK(!(hostMode[9] == OUTPUT && hostLevel[9] == LOW && hostLevel[10] == LOW));
    if (mode == OUTPUT && (pin == 8 || pin == DO1 || pin == DO2) && hostMs < 1000)
        startLevels &= level == LOW;
    look();
}

// ---- The Nano's own ADC
static int bus = 467;
static bool busOpen = false; // the joint at A6
static int busAfter = 0;     // so many conversions of A6 still show the charge of another pin
static int held;             // the sampling capacitor
static int zeros, a6s, others;
static uint16_t convertStub(uint8_t admux)
{
    CHECK((admux & 0xF0) == _BV(REFS0));
    if ((admux & 0x0F) == 0x0F)
    {
        zeros++;
        return held = 0;
    }
    others += (admux & 0x0F) != 6;
    a6s++;
    if (busAfter)
    {
        busAfter--;
        return held = 467;
    }
    return busOpen ? held : held = bus;
}

static void run(int ms)
{
    while (ms--)
    {
        hostMs++;
        loop();
        look();
    }
}
static void send(const char *s)
{
    Serial.in += s;
    run((int)strlen(s));
}
static bool printed(const char *s) { return Serial.out.find(s) != std::string::npos; }
static bool allIsOff() { return hostLevel[EN] == LOW && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW && !dac[0] && !dac[1]; }
static bool quiet(int ms) // nothing comes on by itself
{
    sawVolts = sawDigital = false;
    run(ms);
    return !sawVolts && !sawDigital;
}
static void press() { hostLevel[STOP] = LOW; hostEdge(); }
static void release() { hostLevel[STOP] = HIGH; hostEdge(); }
static void everythingOn()
{
    send("a912");
    CHECK(volts(0) == 4000 && volts(1) == 4000 && digital(DO1) && digital(DO2));
}
static bool ledIs(int r, int g, int b) { return bsc_host_led_frame[1] == r && bsc_host_led_frame[0] == g && bsc_host_led_frame[2] == b; }
static bool ledBlue() { return ledIs(0, 0, 50); }
static bool ledGreen() { return ledIs(0, 25, 0); }
static bool ledRed() { return ledIs(50, 0, 0); }
static bool ledAmber() { return ledIs(50, 16, 0); }
static int atSpi; // the stop comes at this byte, and is over in no time
static void stopInSpi()
{
    if (--atSpi == 0)
        hostEdge();
}

int main()
{
    hostSpi = spi;
    hostConvert = convertStub;
    hostOnPin = onPin;
    for (int i = 0; i < 8; i++)
        analogIn[i] = i < 4 ? 0 : 2560;

    // The start: every output at its safe level before it is one, plain inputs.
    hostLevel[STOP] = HIGH;
    hostLevel[EN] = hostLevel[DO1] = hostLevel[DO2] = HIGH; // the pins float
    Serial.in = "a912";
    static int blueReads;
    static bool blue = true; // all through the boot wait
    hostOnRead = [] {
        blueReads++;
        blue &= ledBlue();
    };
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    hostOnRead = nullptr;
    CHECK(blue && blueReads > 100 && ledBlue());
    CHECK(startLevels && hostMs >= 1000);
    CHECK(hostMode[8] == OUTPUT && hostMode[DO1] == OUTPUT && hostMode[DO2] == OUTPUT);
    CHECK(hostMode[9] == OUTPUT && hostMode[10] == OUTPUT && hostLevel[9] == HIGH && hostLevel[10] == HIGH);
    CHECK(hostMode[STOP] == INPUT && hostMode[A2] == INPUT && hostMode[A3] == INPUT);
    CHECK(hostIsrPin == STOP && hostIsrMode == CHANGE);
    CHECK(hostWdtWentOff && hostWdtOn);
    // Nothing comes on by itself, nor from what was sent before the reset.
    CHECK(quiet(5000) && allIsOff() && ledGreen());
    CHECK(hostWdtResets == 5000);

    // The line, once a second.
    hostLevel[A2] = 1;
    hostLevel[A3] = 0;
    const uint16_t codes[8] = {3000, 1, 2, 4095, 18, 2048, 2560, 4048};
    for (int i = 0; i < 8; i++)
        analogIn[i] = codes[i];
    run(1000);
    Serial.out.clear();
    run(5000);
    int lines = 0;
    for (char c : Serial.out)
        lines += c == '\n';
    CHECK(lines == 5);
    CHECK(Serial.out.find("D2=1 A2=1 A3=0 A6=467 CH0-7=3000 1 2 4095 18 2048 2560 4048 AO=off DO=0 0\r\nD2=1 A2=1 ") == 0);
    // The longest fits.
    for (int i = 0; i < 8; i++)
        analogIn[i] = 4095;
    everythingOn();
    bus = 1023;
    press();
    Serial.out.clear();
    run(2000);
    CHECK(printed("D2=0 A2=1 A3=0 A6=1023 CH0-7=4095 4095 4095 4095 4095 4095 4095 4095 AO=off DO=0 0 STOP NO 12V\r\n"));
    release();
    bus = 467;
    run(100);

    // The example in docs/testing.md.
    for (int i = 0; i < 8; i++)
        analogIn[i] = i < 4 ? 0 : 2560;
    hostLevel[A3] = 1;
    send("a91");
    Serial.out.clear();
    run(1100);
    CHECK(printed("D2=1 A2=1 A3=1 A6=467 CH0-7=0 0 0 0 2560 2560 2560 2560 AO=4000 DO=1 0\r\n"));
    send("x");

    // Codes 5 and 9 do nothing before a, not even in the DAC: it could wake up.
    dacWords = 0;
    send("59590");
    run(50);
    CHECK(allIsOff() && dacWords > 0);
    // a: 0 V whatever the DAC held.
    for (int again = 0; again < 2; again++)
    {
        dac[0] = dac[1] = 4000;
        sawVolts = false;
        Serial.in = "a";
        loop();
        CHECK(!sawVolts && hostLevel[EN] == HIGH && !dac[0] && !dac[1]);
        if (!again)
            send("x");
    }
    Serial.out.clear();
    send("5");
    CHECK(volts(0) == 2000 && volts(1) == 2000);
    run(20);
    CHECK(printed(" AO=2000 DO=0 0\r\n")); // at once, not after a second
    send("9");
    CHECK(volts(0) == 4000 && volts(1) == 4000);
    send("0");
    CHECK(!volts(0) && !volts(1) && hostLevel[EN] == HIGH);
    send("9a"); // a starts from 0 V
    run(20);
    CHECK(!volts(0) && !volts(1) && hostLevel[EN] == HIGH);
    CHECK(!dacBad);
    // The digital outputs, each on its pin. No toggle: only x switches them off, and 0 only
    // the voltage.
    for (int first = 0; first < 2; first++)
    {
        const char *const c[2] = {first ? "2" : "1", first ? "1" : "2"};
        const int pin[2] = {first ? DO2 : DO1, first ? DO1 : DO2};
        for (int again = 0; again < 3; again++)
        {
            send(c[0]);
            CHECK(digital(pin[0]) && !digital(pin[1]));
        }
        for (int again = 0; again < 3; again++)
        {
            send(c[1]);
            CHECK(digital(pin[0]) && digital(pin[1]));
        }
        send("a90");
        CHECK(!volts(0) && !volts(1) && digital(DO1) && digital(DO2));
        send("x");
        CHECK(allIsOff());
    }
    // x behind what is still unread: off in the end.
    Serial.in = "a91212x";
    run(7);
    CHECK(allIsOff() && quiet(100));
    // Line ends and other characters do nothing.
    send("a9");
    send("\r\nAX3 b");
    CHECK(volts(0) == 4000 && !digital(DO1) && !digital(DO2));
    everythingOn();
    send("x");
    CHECK(allIsOff());

    // A spoiled write lasts 10 ms at most, on or off.
    for (const char *state : {"a9", "x"})
    {
        send(state);
        dac[0] = 1234;
        dac[1] = 77;
        run(10);
        CHECK(dac[0] == dac[1] && dac[0] == (*state == 'a' ? 4000 : 0));
    }

    // A stop: the enables stay for half a second and the DAC gets nothing, so that the scope
    // shows the hardware alone.
    everythingOn();
    press();
    int selects = 0;
    static int *count = &selects;
    onSpi = [] { *count += hostLevel[9] == LOW; };
    Serial.out.clear();
    run(500);
    CHECK(hostLevel[EN] == HIGH && hostLevel[DO1] == HIGH && hostLevel[DO2] == HIGH);
    CHECK(selects == 0 && ledRed());
    onSpi = nullptr;
    run(1);
    CHECK(hostLevel[EN] == LOW && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW);
    CHECK(dac[0] == 4000); // its clock is blocked
    run(1000);
    CHECK(printed("D2=0 ") && printed(" AO=off DO=0 0 STOP\r\n") && !printed("NO 12V"));
    release();
    CHECK(quiet(20) && ledRed());
    CHECK(quiet(5000) && ledGreen() && allIsOff());
    // Then only what a new character asks for.
    send("9");
    CHECK(allIsOff());
    send("1");
    CHECK(digital(DO1) && !digital(DO2) && !volts(0));
    dac[0] = 4000; // the write of 0 in a counts, not the one before it
    sawVolts = false;
    send("a");
    CHECK(!sawVolts && hostLevel[EN] == HIGH);

    // A stop that is over within the half second: off with the release, before any pass.
    for (int ms : {1, 5, 100, 400})
    {
        everythingOn();
        press();
        run(ms);
        CHECK(hostLevel[EN] == HIGH);
        release();
        CHECK(hostLevel[EN] == LOW && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW);
        run(1);
        CHECK(allIsOff() && quiet(2000));
    }
    // One shorter than a pass, which only the interrupt sees.
    everythingOn();
    hostEdge();
    CHECK(hostLevel[EN] == LOW && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW);
    dac[0] = dac[1] = 77;
    run(1);
    CHECK(ledRed() && allIsOff() && quiet(2000));
    // Over, and back before the pass: still off for good.
    everythingOn();
    press();
    release();
    press();
    run(100);
    CHECK(hostLevel[EN] == LOW && hostLevel[DO1] == LOW);
    release();
    run(1);
    CHECK(allIsOff() && quiet(2000));
    // One that comes inside a command, at any byte of the DAC's or while the pin is set.
    for (atSpi = 1; atSpi <= 4;)
    {
        const int at = atSpi;
        dac[0] = dac[1] = 4000;
        onSpi = stopInSpi;
        Serial.in = "a";
        loop();
        onSpi = nullptr;
        CHECK(atSpi <= 0 && hostLevel[EN] == LOW);
        run(100);
        CHECK(allIsOff());
        atSpi = at + 1;
    }
    for (const char *c : {"1", "2", "a"})
    {
        static bool armed;
        armed = true;
        static void (*const board)(uint8_t, int, int) = onPin;
        hostOnPin = [](uint8_t pin, int level, int mode) {
            board(pin, level, mode);
            if (armed && level == HIGH && (pin == DO1 || pin == DO2 || pin == EN))
            {
                armed = false;
                hostEdge(); // masked until the pin is set
            }
        };
        Serial.in = c;
        hostMs++;
        loop();
        hostOnPin = onPin;
        CHECK(!armed && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW);
        run(30);
        CHECK(allIsOff() && quiet(1000));
    }

    // One that comes and goes just before the pin is set.
    for (const char *c : {"1", "2", "a"})
    {
        static bool armed;
        armed = true;
        hostBeforePin = [](uint8_t pin, int level) {
            if (armed && level == HIGH && (pin == DO1 || pin == DO2 || pin == EN))
            {
                armed = false;
                hostEdge();
            }
        };
        Serial.in = c;
        hostMs++;
        loop();
        hostBeforePin = nullptr;
        CHECK(!armed && hostLevel[DO1] == LOW && hostLevel[DO2] == LOW && hostLevel[EN] == LOW);
        run(30);
        CHECK(allIsOff() && quiet(1000));
    }
    // One that comes and goes after the pass has looked at the line: a 9 in that pass, and
    // the repeated write, do not reach the DAC any more.
    everythingOn();
    static int conversions;
    conversions = 0;
    hostConvert = [](uint8_t admux) {
        if (++conversions == 1)
            hostEdge();
        return convertStub(admux);
    };
    hostMs += 20;
    Serial.in = "9";
    loop();
    hostConvert = convertStub;
    CHECK(hostLevel[EN] == LOW);
    run(100);
    CHECK(allIsOff() && quiet(1000));

    // The 12 V: 330 to 650 counts are good.
    for (int good : {330, 650})
    {
        bus = good;
        run(5);
        everythingOn();
        run(1000);
        CHECK(volts(0) == 4000 && digital(DO1) && digital(DO2));
        bus = good == 330 ? 329 : 651;
        Serial.out.clear();
        run(1);
        CHECK(allIsOff() && ledAmber());
        run(1100);
        // A stop on top: red, and amber again after it.
        press();
        run(1);
        CHECK(ledRed());
        release();
        run(30);
        CHECK(ledAmber() && allIsOff());
        CHECK(printed(good == 330 ? " A6=329 " : " A6=651 ") && printed(" AO=off DO=0 0 NO 12V\r\n") && !printed("STOP"));
        send("a912"); // refused
        CHECK(allIsOff());
        bus = 467;
        run(1);
        CHECK(ledGreen()); // the 12 V is back, the outputs are not
        CHECK(quiet(5000) && allIsOff());
    }
    // One reading outside is enough.
    everythingOn();
    bus = 20;
    run(1);
    bus = 467;
    CHECK(quiet(1000) && allIsOff());
    // The 0 V channel and A6 in turn, four times a pass, and the last one counts.
    zeros = a6s = others = 0;
    run(10);
    CHECK(zeros == 40 && a6s == 40 && !others);
    everythingOn();
    bus = 20;
    busAfter = 3;
    run(1);
    CHECK(allIsOff());
    // An open joint at A6 reads 0.
    bus = 467;
    run(5);
    everythingOn();
    busOpen = true;
    run(1);
    CHECK(allIsOff());
    busOpen = false;
    run(5);
    // Lost during the half second: off at once.
    everythingOn();
    press();
    run(10);
    bus = 0;
    run(1);
    CHECK(hostLevel[EN] == LOW);
    bus = 467;
    release();
    CHECK(quiet(2000) && allIsOff());

    // What was sent before a stop or a gap in the 12 V ended switches nothing on, read or
    // still unread when the pass sees the end.
    for (int hold = 0; hold < 2; hold++)
        for (const char *old : {"a", "1", "2", "a9", "2a91"})
            for (int unread = 0; unread < 2; unread++)
            {
                hold ? void(bus = 20) : press();
                run(600);
                if (!unread)
                    send(old);
                hold ? void(bus = 467) : release();
                do // the last of these passes is the first after the end
                {
                    if (unread)
                        Serial.in = old;
                    run(1);
                } while (estop.asserted());
                CHECK(Serial.in.empty());
                CHECK(quiet(200) && allIsOff());
                send("1");
                CHECK(digital(DO1)); // a new one counts
                send("x");
            }
    // What switches off counts at any time, also in the half second.
    for (const char *off : {"x", "0", "9x", "a0"})
    {
        everythingOn();
        press();
        run(10);
        send(off);
        CHECK(hostLevel[EN] == LOW);
        release();
        CHECK(quiet(1000) && allIsOff());
    }

    // A full receive buffer: off, and nothing on until it has been quiet for 100 ms.
    everythingOn();
    Serial.in = std::string(62, 'b');
    run(1);
    CHECK(volts(0) == 4000 && digital(DO1));
    Serial.in = std::string(60, 'b') + "a91";
    run(1);
    CHECK(allIsOff() && Serial.in.empty());
    for (int i = 0; i < 10; i++)
    {
        Serial.in = "a912";
        run(99);
    }
    CHECK(allIsOff());
    run(2);
    send("1");
    CHECK(digital(DO1));

    // Printing never waits, nor holds anything up.
    everythingOn();
    run(100);
    Serial.room = 0;
    Serial.out.clear();
    run(3000);
    CHECK(Serial.out.empty());
    press();
    run(501);
    CHECK(allIsOff() || hostLevel[EN] == LOW);
    release();
    Serial.room = 5;
    run(1);
    CHECK(Serial.out.size() == 5);
    Serial.room = 0;
    run(3000);
    Serial.room = SERIAL_TX_BUFFER_SIZE - 1;
    run(1000);
    CHECK(Serial.out.find("D2=", 1) == Serial.out.find('\n') + 1); // no line cut short
    CHECK(quiet(1000));

    // The stop held at power-up: red, nothing on, also after the release.
    hostLevel[STOP] = LOW;
    dac[0] = dac[1] = 4000;
    hostMsStep = 1;
    setup();
    hostMsStep = 0;
    run(1);
    CHECK(ledRed());
    run(600);
    send("a91");
    release();
    CHECK(quiet(3000) && ledGreen() && allIsOff());
    CHECK(!sawWake);
    return checkReport("test_sketch");
}
