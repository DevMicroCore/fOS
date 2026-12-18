# fScript in Visual Studio Code

## Install the packaged extension

1. Download [fscript-fos-ui-1.1.1.vsix](../fscript-vscode_extension-1.1.1/fscript-fos-ui-1.1.1.vsix) using **Download raw file** on GitHub.
2. In VS Code, choose **Extensions → … → Install from VSIX…** and select the file. Reload if prompted.
3. Open an app folder containing `app.json`, `layout.ui` and `main.fscript`. Run **fScript: Prepare Tools (fosc + fosrun)**, then **fScript: Run App (fosrun)**.

The [1.1.1 extension guide](../fscript-vscode_extension-1.1.1/source/README.md) targets fOS 4.0.1. Its bundled tools may lack newer APIs.

## Develop for fOS 4.2.0

The [4.2 extension source](../fScript_Development_Environment/vscode-fscript/) includes completions for calendar, time and image APIs. Use the source installation instructions in its [README](../fScript_Development_Environment/vscode-fscript/README.md). Enable only one extension for the fScript language at a time.

Build the [repository compiler and runner](FOSC_FOSRUN.md) and set `fscript.foscPath` and `fscript.fosrunPath` in the 4.2 extension to their absolute paths. Run **fScript: Check Current App** or **fScript: Build Current App**. Check the [counter example](examples/counter) before trying device-specific APIs.

[Language manual](FSCRIPT_FOSC_VM_MANUAL_EN.md) · [Documentation](INDEX.md)
