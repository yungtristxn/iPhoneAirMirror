# Current state

Updated: 2026-12-23. Version 1.1.0. Release branch: main.

## 1.1.0

A visual polish release the user asked for. No protocol or media change.

- Controls, tooltips and right-click menu follow the Windows light/dark app theme;
  tighter grid, one-row volume flyout, level-dependent speaker icon, press feedback.
- Waiting screens, status card and phone frame redrawn; shorter texts throughout.
  Failure causes go to the log, the card says what to do.
- Setup follows light/dark, uses the app icon and has no filler text. Its safety
  checks, their order and the exit codes are unchanged.
- `native/app.manifest` replaces the runtime DPI call. `--help` prints in a terminal.

## Evidence for 1.1.0

Silent checks pass: 146 Rust tests, formatting, Clippy, 20 packaging tests, native
UI/GPU, AAC, FFmpeg boundary, control, lifecycle, three video profiles and worker
deployment. Seen live on this PC, muted and without discovery: dark theme at 100%.
The light theme and 125/200% were only rendered. Separate code, visual, installer
and pre-release reviews; confirmed findings fixed.

**1.1.0 has not been used with an iPhone yet.** Also not checked: a live theme
switch in the running app, a screen reader, production shortcuts and Apps entry.

Published 2026-12-23 from commit f1fa6dc, tag v1.1.0, marked Latest:
https://github.com/yungtristxn/iPhoneAirMirror/releases/tag/v1.1.0
Anonymous downloads match the local hashes. The exact packaged EXE passed the
media, control, lifecycle, profile and worker checks, the test-only installer passed
its lifecycle, and the source ZIP rebuilds offline with an empty Cargo home (using
the already built FFmpeg libraries). The HAP loopback passed on its own build.

| Asset | SHA256 |
|---|---|
| Receiver EXE | dfcf33e3000e0de36e79da33f8ada3254a3b3b7d005cdcbd3caaf03c665bdc78 |
| windows-x64-setup.exe | db668b9c2e9a3cfbfbf800029e0274bd05f62ca4cff2062b85bbd278595ca196 |
| windows-x64-portable.zip | 425f50704b893d363ed139c87b17b4d9d8ff3ced4b9922aec34d4d71596f589d |
| source.zip | a8c4111428931874032a6c119011b59bb2762b5bf0702d042dde0919dbdd0125 |

Known: the EXE contains this build PC's folder paths, from FFmpeg and Rust panic
locations, as in 1.0.0. Remap them at build time in a later release.

Next: mirror an iPhone with sound for 30 minutes on 1.1.0 and record the result.

## 1.0.0

The user tested the beta since October, is happy with it and asked for a full
improvement pass and a stable release. Changes since 0.1.0-beta.1:

- Follows the network: waits for one, or for port 7000, and announces again after
  an address change, resume or failed discovery. Each state has its own screen.
- Starts without an audio output and continues when one appears.
- Keeps the display awake while mirroring. One running copy. Remembers window
  position, size, volume, controls and keep-on-top (`T`).
- Runs directly from the EXE: no launcher script and no Visual C++ runtime.
- Portable ZIP 2.4 MB instead of 24 MB; the complete source is a separate asset.
- Installer without license and summary pages, with an open-now option; upgrades
  close a running copy and remove the beta's bundled source.
- Session log entries every minute and only while mirroring.

## Evidence for 1.0.0

Silent checks pass: 146 Rust tests, Clippy, formatting, 15 packaging tests, native
UI/GPU (190 surfaces, 192 access units), AAC fixtures, FFmpeg boundary, loopback
control and lifecycle, three video profiles, worker deployment, HAP loopback.
Live on this PC, muted: discovery ready in about 1 s, a second receiver waits for
the port and takes over, second launch focuses the first, window state survives.
Installer: refusal, install, upgrade (also with the beta or 1.0 open), uninstall;
user files kept. An independent review found seven defects; all are fixed.
Logs and renders: local/v1/, local/installer-test-*/.

**1.0.0 was released without its own iPhone check.** The physical results in
VALIDATION.md belong to earlier builds, most recently the beta. Not exercised:
network change and sleep on real hardware, production shortcuts and Apps entry.

Published 2026-12-22 from commit d1a12dd, tag v1.0.0:
https://github.com/yungtristxn/iPhoneAirMirror/releases/tag/v1.0.0
Anonymous downloads match the local hashes. The exact packaged EXE passed the
checks above, and the source ZIP rebuilds offline with an empty Cargo home (using
the already built FFmpeg libraries).

| Asset | SHA256 |
|---|---|
| Receiver EXE | d38aeee5b94346e34fa21ddad76580f8073136e0c1a2cf5570160764f5007acf |
| windows-x64-setup.exe | 5f2215672e869d799d5c08e60262eacb0b665882ce122aba2c820e4a9c17b64c |
| windows-x64-portable.zip | 94753bb93851c34feeaca2d70dbc769e479412af00106aed411f1ce1d93777fe |
| source.zip | ae5366b4182c2df1c023df581ad3029ad9e4bb420c204ca84ead2c1d23f2e225 |

## Limits

- A photo can keep its orientation while only the phone UI rotates.
- Selecting the PC takes about 5 s on the phone, mostly before the first
  connection; see STARTUP_TRACE.md. No proven fix.
- HAP pairing is experimental and has no physical audio check.
- App and installer are unsigned.

## Preserved artifacts

The published beta stays at tag v0.1.0-beta.1. Local fallbacks:

| Build | Location | SHA256 |
|---|---|---|
| FFmpeg/legacy, source 55ed35a | dist/AirMirrorLite-ffmpeg-candidate/AirMirrorLite.exe; exact copy dist/AirMirrorLite-verified-legacy-fallback/AirMirrorLite.exe | F928294B01BB7F27ECC1571E4B8F4B301DF153081A696980FE5F7822C7BBDA40 |
| HAP attachment fix, source 0844d2d | dist/AirMirrorLite-hap-candidate/AirMirrorLite.exe | C10FEA1AB69E58C1F2477062580CE652D2525878E5C0C461DC6B6EDB41D34E76 |
| Phone-checked HAP | work/hap-phone-verified-2ff3927/AirMirrorLite.exe | 2FF3927A51B69C9D91875AF1D654352FB1EF1734F7B36A05CABCA0960E9C70A0 |
| FDK, source e06321c / feat/airplay-mvp | dist/AirMirrorLite/AirMirrorLite.exe; exact copy dist/AirMirrorLite-fallback-e06321c/AirMirrorLite.exe | CCD1192625E6193A2CD2564621294CDEE810C8B2198B1639D40DA52E3755ED43 |

The FDK combination is never selected for release packaging. Identity, logs and
private evidence stay under ignored local/ and out of packages.

Canonical docs: SPEC for requirements; RESEARCH for architecture; THIRD_PARTY
for provenance; VALIDATION for commands/evidence; DECODER_EXPERIMENT for AAC
timing; VERIFIED_PAIRING for HAP; STARTUP_TRACE for the startup delay. Earlier
checkpoints are in Git: beta dbe34df, before that 5df8779.
