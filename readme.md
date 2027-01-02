## Why?

If you write code, you type ( ) { } [ ] = _ / all day, and they're scattered: on the number row, behind Shift, off to the far right. On many European layouts it's worse, with brackets and braces behind AltGr.

Each one means a stretch or a two-key contortion, and your hand leaves its home position and has to find the way back.

With _ForkingMachine_, the symbols come to your fingers:

Stay on the home row. Hold D, J or another layer-key with *one hand*, and type the symbol with the *other* hand -- no reaching for modifiers.
The switch is a letter-key your finger is already **resting** on.
Same symbols on every layout. Your brackets stay put whether Windows is set to US, Italian or Czech.
Your own arrangement. Put the characters you use most under your **strongest** fingers.

Is it for you? If you've ever remapped a key, envied a programmable keyboard, or wished "{" were closer, probably yes.
It takes a few days to get used to holding a letter, so start with the handful of symbols you type most.

## How it works
Hold a letter, unlock a keyboard. Extra symbols on the keys you already have.

More characters, no new hardware. ForkingMachine puts extra layers on top of your usual Windows keyboard layout.

Your _letter_ keys are the *switches*. Tap A and it types a (as usual). But hold A a moment longer and it opens a layer:

A + U → 7, with a whole number pad under your right hand
A + S → (
D + S → #


Out of the box, A and J open the first layer, and D and K the second, so either hand can hold while the other types.
Make it yours. Layers are plain text lines in a config file: choose which keys open them and what every key types,
including characters such as « or ê.

You're in control. Layers are off until you switch on "Enriched keymap" in the tray menu. While it's off, A, J, D and K are ordinary keys.
While layers are on, holding one of these four keys opens its layer instead of repeating the letter.

If you need to repeate them, just tap shortly and repress to get them repeated.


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

## Security
Released builds don't log what you type, and the app has no networking code.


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

## Mac OS, Linux?
Linux: [Xorg](https://github.com/michal-maruska/xorg-fork-plugin), and Wayland through [libinput](https://github.com/michal-maruska/fork-libinput/).

macOS: stay tuned, it's being worked on.
