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

To check declaration order after editing, compile both main sketches with the board settings in the [CrowPanel](CROWPANEL.md) and [Waveshare](WAVESHARE.md) guides.

Do not delete these declarations when refactoring. If new functions are added
with `.ino`-local types in their parameter lists, add their prototypes after
the associated type declarations as well.
