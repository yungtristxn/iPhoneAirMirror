# iPhone Air Mirror

Mirror your iPhone's screen and sound on Windows over your local network.
No cable, account or extra iPhone app needed.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/dark.png">
  <img src="assets/screenshots/light.png" width="480" alt="iPhone Air Mirror waiting for an iPhone, with its controls and volume slider">
</picture>

## Install

Download the [installer](https://github.com/yungtristxn/iPhoneAirMirror/releases/download/v1.1.0/iPhoneAirMirror-1.1.0-windows-x64-setup.exe)
or the [portable ZIP](https://github.com/yungtristxn/iPhoneAirMirror/releases/download/v1.1.0/iPhoneAirMirror-1.1.0-windows-x64-portable.zip).
The app isn't code-signed, so Windows may show a warning before the first start.

Needs 64-bit Windows 10 (1703+) or 11, a GPU with H.264 decoding and an audio output.
Windows N also needs the [Media Feature Pack](https://support.microsoft.com/en-us/windows/experience/platform-variants/media-feature-pack-for-windows-n).

## Use

1. Open iPhone Air Mirror. Allow network access if Windows asks. Both devices must
   be on the same network.
2. On your iPhone, open **Control Center → Screen Mirroring → iPhone Air Mirror**.

Drag the window to move it, or its bottom-right corner to resize it.

| Key | | Key | |
|---|---|---|---|
| `M` | Mute | `T` | Keep on top |
| `↑` `↓` | Volume | `C` | Hide controls |
| `F11` | Fullscreen | `D` `Esc` | Disconnect |
| `0` | Default size | `Alt+F4` | Close |

[GPL-3.0](LICENSE.md) · [Build and development](docs/VALIDATION.md) · Not affiliated with Apple.
