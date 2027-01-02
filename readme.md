## Installation

1. Download `fork-windows-hook.exe` and `config.txt` from the latest release.
2. Run `fork-windows-hook.exe`.


## Usage

While it runs, Forking Machine shows an icon in the notification area
(system tray, next to the clock). **Right-click the icon** to open its menu.

If you don't see the icon, click the **^** (*Show hidden icons*) arrow.
You can drag the icon from there onto the taskbar to keep it visible.


## Configuration:
If first time, let it create its config folder by "Reload config" action.

Then copy the downloaded `config.txt` to `%APPDATA%\ForkingMachine\`
   (usually `C:\Users\<user>\AppData\Roaming\ForkingMachine\`).
To open the folder, press <kbd>Win</kbd>+<kbd>R</kbd>, type
`%APPDATA%\ForkingMachine` and press <kbd>Enter</kbd>.

Then again "Reload config".



## Key layers

A key can fork to a hidden layer instead of a modifier: `L1`..`L9`. What each layer
types is set in `config.txt`:

    65 L1
    layer L1 qwert !{}}@
    layer L1 "space" 0

- Until "Enriched keymap" is on (tray menu, or `enriched-keymap on`), keys bound to a layer do not
  fork at all: they type and autorepeat as usual. Off by default.
- Keys are positions, named as on a US keyboard. Digits are typed as numpad keys.
- The file is UTF-8. It is read at start and on "Reload config".
- With two layer keys down, the last one pressed wins.

## Debugging

Released builds contain no key logging and have no "Debug logging" menu item. They only report
startup and configuration problems.

To log keys, use the `fork-windows-hook-keylog` CI artifact, or configure with
`-DFORK_KEY_LOG=ON`. Logging is off at every start. "Debug logging" in the tray menu turns it on
until you exit; the icon is red while it is on. To have it on from startup, set the DWORD `debug`
to 1 under `HKCU\Software\ForkingMachine` by hand.

download DebugView https://learn.microsoft.com/en-us/sysinternals/downloads/debugview
invoke ... dbgview64 from the zip (Agree to license)

Start DebugView, make sure Capture → Capture Win32 is checked, then run the hook. A Visual Studio or WinDbg
session attached to the process shows the same output.

Event Viewer is still useful if the program crashes: look under Windows Logs → Application for an "Application
Error" entry naming fork-windows-hook.exe.

Since the key log includes what you type, don't type passwords while capturing, and check a capture before sharing it.
