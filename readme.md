# ForkingMachine for Windows

**Hold a letter, unlock a keyboard.** Extra symbols on the keys you already have.

Tap `A` and it types *a*. Hold it, and your **other** hand has new keys.
Hold a key on one side, type the symbol on the other:

| Hold (one hand) | Press (other hand) | You get |
|-----------------|--------------------|---------|
| `A` (left)      | `U` (right)        | `7` (a number pad under your right hand) |
| `D` (left)      | `U` (right)        | `{` |
| `J` (right)     | `S` (left)         | `(` |
| `K` (right)     | `S` (left)         | `#` |

## Why?

Programmers type `( ) { } [ ] = _ /` all day, often with a stretch, Shift or AltGr.
Here they come to your fingers: stay on the home row, hold a key with one hand, type with the other.
The symbols stay put on any Windows layout, and you choose where each one goes.

## Install

1. Download `fork-windows-hook.exe` and `config.txt` from the latest release.
2. Run the exe. Its icon appears in the notification area (maybe behind **^**).
3. Copy `config.txt` to `%APPDATA%\ForkingMachine\` (the folder is created on first run).
4. Right-click the icon → **Reload config**, then turn on **Enriched keymap**.

## Configure

Layers are plain text in `config.txt` (UTF-8, so `«` or `ê` work too):

    65 L1
    layer L1 qwert !{}}@
    layer L1 "space" 0

The first line makes key `A` (virtual-key code 65) open layer `L1`. The others say what
`Q W E R T` and space type in it. Don't add comments at the end of these lines.

- In the sample file, `A` and `J` open `L1`, `D` and `K` open `L2`. Layers go up to `L9`.
- Keys are named by their position on a US keyboard. Digits are typed as numpad keys.
- With two layer keys held, the last one wins.
- While **Enriched keymap** is off, layer keys are ordinary keys.
- To auto-repeat a layer key: tap it, then press again and hold.

## Security

Released builds don't log what you type, and the app has no networking code.

## Debugging

Key logging exists only in the `fork-windows-hook-keylog` CI artifact (or build with `-DFORK_KEY_LOG=ON`).

1. Start [DebugView](https://learn.microsoft.com/en-us/sysinternals/downloads/debugview) with *Capture → Capture Win32* checked.
2. Choose **Debug logging** in the tray menu. The icon is red while logging.

To log from startup, set the DWORD `debug` to 1 under `HKCU\Software\ForkingMachine`.
A capture contains what you type: don't enter passwords, and check it before sharing.
For crashes, see Event Viewer → *Windows Logs → Application*.

## Linux, macOS?

- Linux: [Xorg](https://github.com/michal-maruska/xorg-fork-plugin), or Wayland via [libinput](https://github.com/michal-maruska/fork-libinput/).
- macOS: stay tuned, it's being worked on.
