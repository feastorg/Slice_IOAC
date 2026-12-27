---
title: "Changelog"
description: "Project changelog following Keep a Changelog conventions."
---

Follows [Keep a Changelog](https://keepachangelog.com/en/1.0.0/). Use semantic versioning.

## [Unreleased]

### Added

- D85 (B340A) in front of the 5 V buck. Before, USB put about 4 V on the 12 V bus when the 12 V was off, and
  up to 3.7 V on J6's 12V terminal. The analog outputs still do not go to 0 V on USB alone (README).
- R94 to R96 and C82 bring the 12 V to A6, so that a sketch can see that it is gone, switch every output off and
  keep it off.
- A bench test sketch in `firmware/`, for steps 10 to 15 of the [power-up page](testing.md).

## [v0.0.0] – 2025-XX-YY

### Added

- Write here...
