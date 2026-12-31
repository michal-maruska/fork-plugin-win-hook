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



## Debugging

download DebugView https://learn.microsoft.com/en-us/sysinternals/downloads/debugview
invoke ... dbgview64 from the zip (Agree to license)

Start DebugView, make sure Capture → Capture Win32 is checked, then run the hook. A Visual Studio or WinDbg
session attached to the process shows the same output.

Event Viewer is still useful if the program crashes: look under Windows Logs → Application for an "Application
Error" entry naming fork-windows-hook.exe.

Since this log includes key codes, don't type passwords while capturing, and check a capture before sharing it.
