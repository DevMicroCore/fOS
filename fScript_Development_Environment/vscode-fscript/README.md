# fOS fScript 4.2 Tools for VS Code

Language support for **fOS 4.2.0** (`fosc` 0.14.0, fAPP bytecode 1.8), based on the compiler source files in this project. All UI and native APIs listed by the compiler are represented in `src/catalog.json`; IDE completions are filtered by the widget types defined in `layout.ui`.

## Install or update

1. Open **VS Code** → **Extensions** → `...` → **Install from VSIX...**.
2. Select `fos-fscript-0.4.2.vsix` and reload the VS Code window.
3. Open a folder containing an fOS app (`main.fscript`, `layout.ui`, `app.json`).
4. If you installed an older fScript extension, disable it if both extensions compete for the `.fscript` language association.

Alternatively, unpack this extension source and use **Developer: Install Extension from Location...** (if available), or copy its directory to VS Code's local extensions folder. The VSIX installation route is recommended.

This package does not include compiled `fosc` or `fosrun` binaries. Build them on your own computer:

```sh
cd fScript_Development_Environment/fosc
make
make test
```

The extension searches for `fScript_Development_Environment/fosc/build/fosc` and `build/fosrun` above your open app folder. If that directory is elsewhere, set **fscript.foscPath** and **fscript.fosrunPath** in VS Code settings to the actual executable paths. On Windows, use `fosc.exe` and `fosrun.exe`.

## Editing and IntelliSense

- Syntax highlighting: `.fscript`, `layout.ui`, `main.ui` (the `.ui` language selection may need to be set once for unrelated `.ui` files).
- Autocomplete for **all 42 native functions**, **all 19 UI methods**, all 6 UI properties, the 14 supported widgets, system/UI events, constants, keywords, functions and variables.
- Context-aware UI completion based on matching IDs in `layout.ui`:
  - `cal_month.` → `set_date(year, month)` and `set_today(year, month, day)`
  - `roller_hours.` → `set_numbers(first, last)`
  - `on app.` → `start`, `timer`, `close`, `theme_changed`
  - `on btn_reset.` → supported button events.
- Signature hints while entering arguments, hover documentation, jump-to-definition from a named fScript UI object to its layout line.
- `layout.ui` field and value suggestions, including **relative positions** such as `x=20%;w=60%` and color/theme values.
- Clock and audio APIs including `time_hms()`, `time_millis()`, `time_elapsed(start_millis)`, `time_format_hms(seconds)` and `audio_play("./src/timer.mp3")`.

Example:

```fscript
on app.start
  cal_month.set_date(time_year(), time_month())
  roller_minutes.set_numbers(0, 59)
  timer.start(100)
end

on app.timer
  lbl_current.text = time_hms()
end
```

## Commands

Open `main.fscript` or `layout.ui`, then run these from the VS Code Command Palette (`Cmd/Ctrl + Shift + P`):

| Command | Action |
| --- | --- |
| `fScript: Check Current App` | `fosc check main.fscript --ui layout.ui`, problems shown in VS Code |
| `fScript: Build Current App` | Write `main.fapp` beside the source using `fosc build` |
| `fScript: Verify main.fapp` | Check compiled bytecode CRC and compatibility |
| `fScript: Preview CrowPanel (800×480)` | Build and launch `fosrun --size 800x480 --serve` |
| `fScript: Preview Waveshare (1024×600)` | Build and launch `fosrun --size 1024x600 --serve` |
| `fScript: Select fosc Executable` | Choose the local compiler binary |

`fosc check` is also invoked automatically when saving an `.fscript`/`.ui` file, when the compiler is installed. Diagnostics are grounded in the actual `fosc` output; IntelliSense alone does not guarantee that an app compiles. A preview simulates audio and does **not** emulate Waveshare/CrowPanel hardware completely.

## Update API completions when fOS changes

Run from the extension folder:

```sh
python3 scripts/sync_catalog.py
npm test
```

The generator re-reads the current `fosc` `Bytecode.cpp`, `Lexer.cpp` and `UiSymbols.cpp`. If the compiler gains a new widget method, also extend the widget compatibility and argument description tables in `scripts/sync_catalog.py`. **Do not add new API suggestions before the compiler supports them.**

This extension requires no npm dependencies for normal use. Its catalog and completion logic can be checked with `npm test` (Node.js required). To repack a VSIX, use `npx @vscode/vsce package` if VSCE is installed, or the bundled `scripts/package_vsix.py`.

## Limitations

The index of local function declarations is lexical (not a full language server), and signature hints for nested expression calls are approximate. The compiler is authoritative for exact arity/type validation. Layout property suggestions are filtered to supported widget kinds; the generator and checks are intentionally conservative.

The 4.2.0 Photos APIs are included in completion and signatures: `device_model`, filtered directory access, `canvas.load_photo` and the permission-checked camera methods. Use the updated firmware and fosc. `fosrun --device waveshare-p4` previews the mode selection; it does not emulate CSI hardware.
