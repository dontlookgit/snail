# Snail

Snail is a desktop music player for **Windows and Linux** that streams music
from your own Deezer account. It has a compact classic desktop interface with a
C++23 / Qt 6 Widgets frontend and a local Go audio engine built on the
[OpenDeezer SDK](https://github.com/Cycl0o0/OpenDeezer).

Snail is an unofficial client, not affiliated with Deezer. Licensed under
AGPL-3.0.

![Snail](docs/screenshots/snail-classic.png)

## Download

Get the latest build from
[Releases](https://github.com/dontlookgit/snail/releases/latest).

| Platform | File | Run |
|---|---|---|
| Windows x64 | `snail-windows-x64.zip` | Extract and run `snail.exe` |
| Linux x64 | `snail-linux-x64.tar.gz` | Extract, then run `./snail-linux-x64/snail` |

The Windows zip includes its own Qt/WebEngine runtime. The Linux archive uses
your system Qt 6, Qt WebEngine, QtKeychain and ALSA/PipeWire. On Ubuntu 24.04:

```bash
sudo apt update
sudo apt install -y qt6-base-dev qt6-svg-dev qt6-webengine-dev \
  qtkeychain-qt6-dev libasound2-dev libnss3 libxcb-cursor0
```

## First run

1. Start Snail.
2. Without a signed-in account it opens in demo mode with placeholder tracks.
3. Choose **File → Log in with Deezer…**, sign in in the embedded browser, and
   finish any verification Deezer asks for.
4. Your Deezer session is saved in the operating system credential store
   (Windows Credential Manager or Linux Secret Service/KWallet), so later
   launches sign in automatically.
5. At startup, your Deezer playlists are loaded into the **Deezer** section of
   the sidebar. **Liked Songs** is always the first entry.

Use **File → Log out** to remove the saved session.

## Using Snail

- **Deezer sidebar:** click **Liked Songs** or any playlist to load its tracks.
  Click a track row to play it.
- **Now Playing:** previous, play/pause, next, stop, seek bar, volume, shuffle,
  repeat off/all/one, and the EQ button.
- **Playlist / Library tabs:** switch between the track list and the placeholder
  Library page.
- **Explore:** Search opens a query prompt and loads matching tracks. Browse and
  Radio currently show placeholder information.
- **F5 / Library → Refresh:** reloads your playlists and the selected view.
- **Tools:** Equalizer and Settings (streaming quality, gapless, ReplayGain,
  crossfade, visualizer, output device).
- **Quality:** Lossless is the default. Snail will not silently play a lower
  quality or a 30-second preview; it asks first.
- **Real-time spectrum:** shown while music plays; it comes from the engine's
  actual audio output, not a decorative animation.

A Deezer Free account works at 128 kbps. Higher bitrates and lossless FLAC
require the matching paid/HiFi plan.

## Build from source

Requirements: CMake 3.28+, Ninja, Go 1.27+, a C++23 compiler, Qt 6.4+ with
Widgets, Network, Svg and WebEngineWidgets, plus QtKeychain. On Linux also
install `libasound2-dev`; on Windows use an MSYS2 UCRT64 shell.

```bash
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
```

Windows (MSYS2 UCRT64):

```bash
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
cmake --build build/release --parallel
./build/release/bin/snail.exe
```

The engine binary `snail-engine` is built alongside the app and started
automatically. Packaging scripts are in `packaging/windows/` and
`packaging/linux/`.

## Limitations

- Output is shared-mode 16-bit / 44.1 kHz, not bit-perfect or exclusive.
- Downloads/offline mode, lyrics UI, MPRIS/SMTC media controls and macOS are not
  implemented.
- Browse and Radio are placeholders.
- The cover illustration and signed-out playlists are placeholder data.

## Credits

- [OpenDeezer SDK](https://github.com/Cycl0o0/OpenDeezer) — AGPL-3.0
- Qt 6, Qt WebEngine — LGPL/GPL
- QtKeychain — BSD-3-Clause

See `LICENSE` and `THIRD_PARTY_NOTICES.md` for details.
