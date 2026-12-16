# VS Code fScript 4.2.0 Extension

The installable VS Code extension is now included at:

`fScript_Development_Environment/vscode-fscript/`

The project root also contains `fos-fscript-0.4.2.vsix` for direct installation.

Use **Extensions → ... → Install from VSIX...** and select that file. Open the app directory in VS Code, compile `fosc` and `fosrun` locally (run `make` from `fScript_Development_Environment/fosc`), and choose **fScript: Check Current App** or **fScript: Build Current App** from the Command Palette. If those executables are in a different location, configure `fscript.foscPath` / `fscript.fosrunPath`.

The extension provides fScript keyword highlighting, all currently implemented built-ins, context-aware UI methods/properties/events, all 14 supported widgets, relative `layout.ui` fields, hover docs, signatures and diagnostics from `fosc`. Includes time, calendar, roller and audio additions for **4.2.0**.

The installed extension does not change the ESP32 firmware or app execution. See [the full VS Code extension README](../fScript_Development_Environment/vscode-fscript/README.md) for setup, suggestions, commands and limitations.
