# fOS 4.2.0 — Arduino auto-prototype compile fix

## Symptom

The Arduino IDE may report `FAppNativeFunction was not declared`,
`EmailLoginConfig was not declared`, `EmailMessageEntry was not declared`,
`WiFiClientSecure was not declared`, or `WifiProfile was not declared`,
followed by numerous misleading `redeclared as different kind of entity` errors.

## Cause and fix

Arduino automatically generates function prototypes for `.ino` source files.
In complex sketches, those generated prototypes may appear before application
struct declarations, breaking valid C++ code.

Both `fOS_Waveshare_P4.ino` and `fOS4.0.ino` now supply 16 matching explicit
prototypes immediately after the shared struct definitions and before the first
function definition. The source function bodies are unchanged.

This changes no firmware behavior and keeps fOS version **4.2.0**.

## Verification

The project host unit tests, AppStore/Clock/stack cleanup source checks, and
`tools/tests/test_arduino_autoprototypes.py` pass. A full Arduino IDE build
against ESP32 Arduino Core 3.3.12 and the target board libraries must still be
performed locally.

Do not delete these declarations when refactoring. If new functions are added
with `.ino`-local types in their parameter lists, add their prototypes after
the associated type declarations as well.
