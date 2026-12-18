# fosc and fosrun

fosc 0.14.0 emits bytecode 1.8. The required firmware also depends on the APIs you use. Clock and Photos require fOS 4.2.0. Both display sizes use the same compiled app.

## Build and test

On macOS or Linux, start in the repository root with Make and a C++17 compiler installed. On macOS, install the Command Line Tools with `xcode-select --install` if needed.

The build looks for the P4 runtime under `fOS_Waveshare_P4`. Create this local link once if you have a GitHub checkout. Skip the link if a matching source folder already exists there.

```bash
ln -s 'Waveshare_7"_esp32p4/fOS4.x' fOS_Waveshare_P4
cd fScript_Development_Environment/fosc
make
make fosrun_smoke_test
```

The smoke test should print `Count: 1`. The broader `make test` target also references a calculator fixture under the old P4 example directory. In a GitHub checkout use the versioned Calculator example below instead of relying on that fixture.

The default build creates:

```text
build/fosc
build/fosrun
```

Alternatively use CMake:

```bash
cmake -S . -B build-cmake
cmake --build build-cmake
ctest --test-dir build-cmake --output-on-failure
```

## Use

```bash
build/fosc lex examples/lexer_demo.fscript
build/fosc parse examples/lexer_demo.fscript
build/fosc check examples/lexer_demo.fscript --ui examples/lexer_demo.ui
build/fosc build examples/lexer_demo.fscript --ui examples/lexer_demo.ui -o build/main.fapp
build/fosc verify build/main.fapp
build/fosc disasm build/main.fapp
build/fosc check examples/system_api_demo.fscript
build/fosc check ../../apps/calculator/2.0.1/calculator/main.fscript --ui ../../apps/calculator/2.0.1/calculator/layout.ui
build/fosc build examples/fosrun_demo.fscript --ui examples/fosrun_demo.ui -o build/fosrun_demo.fapp
build/fosrun build/fosrun_demo.fapp --ui examples/fosrun_demo.ui --event btn_add.click
build/fosrun build/fosrun_demo.fapp --ui examples/fosrun_demo.ui --serve --open
```

Lexer errors use stable codes:

| Code | Meaning |
| --- | --- |
| `FS000` | Source file cannot be opened |
| `FS001` | Unexpected character |
| `FS002` | Unterminated string |
| `FS003` | Unknown escape sequence |
| `FS004` | Unterminated block comment |
| `FS005` | Malformed number exponent |
| `FS201` | Unexpected parser token |
| `FS202` | Required parser token is missing |
| `FS203` | Invalid assignment target |
| `FS204` | More than 255 parameters or arguments |
| `FS205` | Malformed event reference |
| `FS301–FS303` | Invalid, duplicate or excessive UI IDs |
| `FS304–FS330` | Code-generation, native-call and embedded-limit errors |
| `FS401–FS405` | fAPP serialization errors |
| `FS411–FS419` | Invalid, incompatible or damaged fAPP file |
| `FS420–FS422` | Build command/output errors |
| `FS501–FS520` | Semantic, type, function, native API and UI-compatibility errors |
| `FS601–FS608` | Instruction, index, control-flow and stack-verification errors |

Supported input includes identifiers, numeric and string literals, fScript
keywords, arithmetic/comparison/boolean operators and Lua/JavaScript-style
comments. Every token retains its source line, column and byte offset.

The parser supports variables, functions, event handlers, `if`/`else`,
`return`, calls, member access and assignments. Its expression precedence is:
assignment, `or`, `and`, equality, comparison, addition/subtraction,
multiplication/division/modulo, unary operators, then calls and member access.
Parser recovery reports multiple independent errors in one run where possible.

The code generator assigns numeric slots to globals, locals and functions. It
resolves supported UI properties, methods and events against the selected
`.ui` file and writes only numeric UI object IDs. `.fapp` 1.0 contains an
80-byte header, constant/function/event/code sections, a source hash, minimum
fOS version and CRC-32. `fosc build` validates its own output before reporting
success.

The semantic pass infers known primitive types, keeps untyped parameters
dynamic, validates function signatures and applies object-specific UI rules.
Constant expressions are folded conservatively by default; use
`--no-optimize` to compare unoptimized bytecode. The verifier walks every
instruction and control-flow edge before an output file is accepted.

String concatenation accepts scalar values, so status labels can use
expressions such as `"Klicks: " + counter`.

Named layouts support `label`, `button`, `textarea`, `switch`, `checkbox`,
`panel`, `roller`, `dropdown`, `keyboard`, `canvas`, `slider`, `tabview`, `tab` and `calendar`. The optional `parent=` field
nests controls inside a previously declared panel; `target=` attaches a
keyboard to its target textarea, including targets declared later in the layout. `font=20|24|40`, `hidden=`,
`radius=`, `border=`, `placeholder=` and `align=` provide bounded styling.
Keyboard handlers use `on keyboard_id.ready` for the checkmark and
`on keyboard_id.cancel` for the cancel key.
On fOS, touching or focusing the target textarea also shows the attached
keyboard and brings it to the foreground.

## Language reference

[fScript manual (English)](FSCRIPT_FOSC_VM_MANUAL_EN.md) · [Handbuch (Deutsch)](FSCRIPT_FOSC_VM_HANDBUCH_DE.md) · [VS Code](VS_CODE_FSCRIPT.md)

## Preview both display sizes

Run one preview at a time from the compiler folder. Stop the first server before starting the second.

```sh
./build/fosrun ../../apps/radio/2.0.0/radio/main.fapp --ui ../../apps/radio/2.0.0/radio/layout.ui --size 800x480 --serve
./build/fosrun ../../apps/radio/2.0.0/radio/main.fapp --ui ../../apps/radio/2.0.0/radio/layout.ui --size 1024x600 --serve
```

`--sd-root <directory>` provides read-only local SD fixtures. Audio is simulated,
not decoded or played. See [Radio and audio APIs](FSCRIPT_RADIO_AUDIO.md).

### Photos and device/image APIs

Photos 1.0.0 adds a shared photo library and slideshow, with a Waveshare-only native CSI camera mode. See [Photos, permissions, API reference and validation](PHOTOS.md).
