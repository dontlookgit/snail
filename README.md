# Snail

A cross-platform desktop music player for **Windows and Linux**, built as a
C++23 / Qt 6 Widgets frontend with a local Go audio engine on top of the
[OpenDeezer SDK](https://github.com/Cycl0o0/OpenDeezer).

The interface follows the confirmed reference structure, restyled as
classic 2005–2012 desktop audio software: charcoal gradients, thin metallic
bevels, brushed-metal playback buttons, recessed sliders, physical raised tabs,
muted purple gradient selections, a traditional scrollbar, compact Tahoma
typography and dense information layout. Fusion is the style foundation; QSS,
a QProxyStyle, and small custom-painted widgets provide the appearance.

Snail is an unofficial Deezer client, not affiliated with Deezer. Personal and
educational use only. Licensed **AGPL-3.0**.

## Run it

- **Packaged app:** `dist\snail-windows-x64\snail.exe`
- **Archive:** `dist\snail-windows-x64.zip`
- **Build-tree app:** `build\release\bin\snail.exe`
- **Engine sidecar:** `snail-engine.exe` sits next to the frontend and is
  started/restarted automatically.
- **Release assets:** `snail-windows-x64.zip` (Windows portable bundle with Qt,
  Qt WebEngine and compiler runtime) and `snail-linux-x64.tar.gz` (Ubuntu 24.04
  x86_64 `snail` + `snail-engine`; uses the system Qt 6/WebEngine/QtKeychain
  runtime listed under Linux build prerequisites).

The window opens at a compact **1180 × 700** default (minimum 1024 × 660).
**View → Restore reference size (1536 × 1024)** restores the original capture
dimensions. No credentials are needed to see the UI: when signed out it opens
in **demo mode** with the reference content (After Dark — Mr.Kitty — Time, 8
tracks / 35:47, 2:14 of 4:17 initially, 100% volume, FLAC · 16-bit / 44.1 kHz ·
904 kbps). Sign in with **File → Log in with Deezer…** to use your library and
live engine playback.

When a saved Deezer session is restored at startup (or after logging in), the
app immediately pulls the account's playlists (`library.playlists`) and populates
the **Deezer** sidebar section with them. **Liked Songs** is the first, special
entry; every account playlist follows as its own clickable child (long names are
elided with the full name in a tooltip). A large playlist list scrolls inside
the sidebar instead of squeezing the rows.

Developer switch: set `SNAIL_DEMO_MODE=1` before launching to skip the stored
keychain session and inspect the signed-out reference data without touching real
account credentials.

## Design system — single source of truth

All colors, typography, spacing, radii, strokes, shadows, texture parameters
and fixed metrics live in **[`app/DesignTokens.h`](app/DesignTokens.h)**.

- `resources/theme.qss` is a template containing `{tokenName}` references only:
  **zero raw hex colors or pixel values**.
- `app/Theme.cpp` substitutes the tokens, installs a **QProxyStyle** over Fusion
  (it only suppresses mnemonic underlines via `SH_UnderlineShortcut`), applies
  the Tahoma → Segoe UI font stack at point sizes, and provides the subtle text
  shadow helper.
- Widgets, dialogs, custom painting and the table model use the same tokens.
  No raw hex values exist outside `DesignTokens.h`.

### Classic desktop treatment

- **Surfaces:** charcoal top-to-bottom gradients on the window, menu bar, hero,
  sidebar, tabs, table frame, scrollbar, status bar and dialogs.
- **Borders:** 1 px metallic bevels — light top/left, dark bottom/right for
  raised panels and buttons; dark top/left, light bottom/right for recessed
  table, input and slider interiors.
- **Buttons:** `MetalButton` (in `app/ClassicChrome.cpp`) custom-paints a
  brushed-metal vertical gradient with horizontal machined lines, top specular
  highlight, dark bottom shadow and a square bevel. It is used for transport,
  shuffle, repeat and EQ. Pressed state swaps the bevel direction; checked state
  uses a muted purple gradient.
- **Sliders:** recessed charcoal grooves with muted purple gradient fill and a
  raised dark-metal handle with a bright top/left edge.
- **Tabs:** physical raised tabs with metallic top highlight; the active tab is
  taller, uses a muted purple gradient and joins the table panel.
- **Selection:** sidebar and table current-row selections use muted purple
  top-to-bottom gradients instead of flat fills.
- **Scrollbar:** traditional fixed arrows with beveled buttons and a metallic
  gradient thumb; works as a real scrollbar for overflow.
- **Texture:** `TexturedMenuBar`, `Sidebar` and `TexturedHeaderView` paint
  subtle horizontal machined lines using token alpha values.
- **Title bar:** native Windows / Linux desktop-environment decorations are used
  (no frameless custom chrome). The title and window icon are **Snail**.
- **Typography:** Tahoma / Segoe UI; 9 pt base UI, 13 pt hero title, normal
  weight almost everywhere (only window title, hero title, active tab, headers
  and the active/current row use weight 600).
- **Icons:** monochrome silver desktop icons in `resources/icons`.
- **No rounded corners:** radius tokens resolve to zero throughout.
- **Toolbar separators:** vertical bevel lines divide transport,
  shuffle/repeat, and volume groups in the hero control row.

### Reference metrics (tokens)

| Region | Compact value |
|---|---|
| Window default / minimum | 1180 × 700 / 1024 × 660 |
| Title bar | Native OS/desktop-environment decoration; title and icon: Snail |
| Menu bar | 24 px, 9 pt items, no mnemonic underlines |
| Content gutter / panel gap | 8 px / 8 px |
| Now Playing hero | 198 px high, 12 px side padding, 10 px vertical padding |
| Artwork | 160 × 160 px, 1 px metallic frame |
| Spectrum | 58 px high, top inset 8, right inset 24, 48 bars, 3 px gap |
| Transport buttons | 40 × 38 px, 18 px icons, 4 px gap |
| Sliders | seek groove 6 px / handle 10 × 16; volume groove 5 px / handle 9 × 14 |
| Sidebar | 248 px wide, 24 px group rows, 22 px child rows, 16 px icons |
| Tabs | 26 px strip, 24 px active / 22 px inactive, 92 px wide |
| Table | header 26 px, rows 24 px; columns 40 / stretch / 200 / 200 / 76 / 64 px |
| Scrollbar | 16 px wide, 16 px arrows, 6 px glyph |
| Status bar | 26 px high |

## Implemented interface

- **Title bar:** supplied by the native Windows or Linux desktop environment;
  the window title is “Snail” and the app icon is the monochrome Snail note.
  Minimize, maximize/restore, close, drag and resize follow the desktop
  environment's own decorations and shortcuts.
- **Menu bar:** File, Library, Playback, View, Tools, Help. All entries work;
  open-menu styling is token-derived because the reference capture has closed
  menus.
- **Now Playing hero:** artwork, title / artist / album / actual format line,
  real-time spectrum, seek slider with time labels, transport controls,
  shuffle, repeat off/all/one, volume, EQ.
- **Sidebar:** collapsible **Deezer** and **Explore** sections. The Library
  section has been removed. Deezer is populated at runtime with **Liked Songs**
  plus the signed-in account's playlists; signed-out demo mode shows Liked Songs
  and three placeholder playlists (Night Drive, After Dark Mix, Chill Mix).
  Explore contains Search, Browse and Radio. The tree scrolls when the playlist
  list is taller than the panel.
- **Playlist tab:** six-column track table with the current row highlighted by
  a muted purple gradient, bold text and equalizer-bars indicator replacing the
  row number.
- **Library tab:** explicit placeholder page (`TODO: Library tab` /
  `TODO: [UNCLEAR]`).
- **Status bar:** `Playing: … — …`, actual format line, divider and
  `N tracks, M:SS`.
- **Dialogs:** Settings, 10-band Equalizer, Login and strict-quality prompt.

## Interactive behavior

### Signed-out demo mode

- Clicking a row plays the selected placeholder track; hero, table highlight,
  seek range, status format and counts update.
- Play/pause toggles icon and the demo clock; next, previous and stop work; the
  demo advances at track end and respects repeat one/all.
- Seek and volume sliders update immediately; shuffle, repeat and EQ toggles
  visibly toggle (checked state is the documented placeholder style).
- Sidebar sections collapse/expand. Liked Songs and the three demo playlist
  entries load reference-derived placeholder lists; Explore → Search filters
  them via an input dialog.
- Playlist/Library tabs switch pages; menus, Settings, Equalizer and Login
  dialogs open.

The demo spectrum is a static reference-shape placeholder, not animated. After
sign-in, spectrum frames come from the engine's real PCM tap and FFT.

### Signed-in mode

- File → Log in with Deezer opens the off-the-record embedded Deezer login.
  Only the `arl` cookie is captured, verified by the sidecar and stored in
  QtKeychain — never in QSettings, logs or command lines.
- Stored sessions are restored silently; expired sessions are removed and the
  app returns to demo mode without blocking startup.
- At startup, session restore verifies the stored ARL, loads **Liked Songs**
  (`library.favorites`) and immediately fetches the account's playlists
  (`library.playlists`) to rebuild the Deezer section. F5/Refresh re-pulls the
  playlist list and reloads the selected view.
- Clicking **Liked Songs** loads favourites; clicking an account playlist loads
  its tracks through `library.playlistTracks`. Explore → Search prompts for a
  query and loads track results.
- Demo playlist entries are never shown while signed in: the demo entries are
  cleared as soon as real mode starts.
- Table click sends `player.playTracks`; transport, seek, volume, shuffle and
  repeat call the real engine; EQ opens the live 10-band equalizer.
- Strict quality policy: Lossless by default; a lower tier or 30-second preview
  is never played silently. The quality prompt offers **Play once / Play
  preview once / Change quality / Cancel**. Actual format, bit depth, sample
  rate and measured average bitrate are shown when known.

## [UNCLEAR] placeholders

1. **Exact typeface family** — [UNCLEAR]; Tahoma → Segoe UI → Noto Sans →
   DejaVu Sans is the closest classic stack.
2. **Library tab content** — explicit “TODO: Library tab / TODO: [UNCLEAR]” page.
3. **Open menus, dialogs, tooltips, hover / focus / pressed / disabled states** —
   token-derived `kPlaceholder*` styles, documented as placeholders.
4. **Shuffle / repeat / EQ checked appearance** — working muted-purple gradient
   placeholder state (`kMetalChecked*` / `kPlaceholderToggleOn*`).
5. **Scrollbar when content fits** — placeholder thumb spans the track between
   both arrow buttons; with overflow it reflects real range and is draggable.
6. **Browse / Radio signed in** — show a `TODO: [UNCLEAR]` information dialog
   (no engine endpoint yet); signed-out demo lists exist.
7. **Demo spectrum** — static reference-shape placeholder; real FFT bars replace
   it after sign-in.
8. **Reference artwork asset** — not supplied; `resources/cover_placeholder.svg`
   is an original token-palette illustration of a hooded headphone-wearing
   figure among purple blossoms.
9. **Canvas grain** — optional subtle paper grain is not reproduced; gradient
   and machined-line textures are used instead.
10. **Demo playlist names** — Night Drive, After Dark Mix and Chill Mix are
    placeholder entries shown only while signed out; real account playlists
    replace them after startup session restore or login.

## Screenshots

- [`docs/screenshots/snail-classic.png`](docs/screenshots/snail-classic.png) —
  default compact 1180 × 700 client area with the **native Windows title bar**
  (“Snail” + app icon + OS window buttons), signed-out demo data, the Deezer
  section populated from demo playlists and no Library sidebar section.

Verified interactively: row playback, pause/resume, shuffle, repeat cycles,
collapse/expand, tab switch, volume, seek, EQ, Settings and Login dialogs,
menus and state highlighting. The signed-in startup path was also exercised
against a real stored session: the Deezer section fetched and listed the
account's playlists automatically, Liked Songs loaded, and a long playlist list
scrolled correctly inside the sidebar. (No account screenshot is stored in the
repository.)

## Architecture

```text
snail process (snail.exe) — C++23 / Qt 6 Widgets
  DesignTokens.h → Theme.cpp (QProxyStyle on Fusion + QSS) → theme.qss
  ClassicChrome (MetalButton, TexturedMenuBar, TexturedHeaderView)
  Sidebar, SpectrumWidget, RetroScrollBar, TrackTableModel
  EngineClient (QProcess, newline-delimited JSON over stdin/stdout)
  QtKeychain session storage, Qt WebEngine login, artwork cache
                     │ anonymous pipes only
                     ▼
snail-engine (Go 1.27, cgo, miniaudio)
  sdk/deezer: auth, browse, stream resolution
  sdk/player: FLAC/MP3 decode, strict quality gate, queue, preload
  PCM tap → FFT analyser → spectrum.frame events
```

- No network port is opened; the engine is a child process.
- Protocol frames are bounded; signed CDN URLs and the ARL never appear in UI
  events or errors. Engine diagnostics go to stderr only.
- The engine imports a pinned fork in `engine/third_party/opendeezer`; local SDK
  changes are listed in `engine/third_party/opendeezer/LOCAL_PATCHES.md`.

## Build

### Windows (verified: MSYS2 UCRT64, GCC 16.2, Qt 6.12.1, Go 1.27.5)

From an MSYS2 UCRT64 shell:

```bash
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-go \
  mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-zlib-ng-compat \
  mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-svg \
  mingw-w64-ucrt-x86_64-qt6-tools mingw-w64-ucrt-x86_64-qt6-webengine \
  mingw-w64-ucrt-x86_64-qtkeychain

cmake -S . -B build/release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
./build/release/bin/snail.exe
```

Package for Windows (PowerShell + MSYS2 UCRT64 installed):

```powershell
powershell -ExecutionPolicy Bypass -File packaging/windows/package.ps1
# -> dist/snail-windows-x64/snail.exe + snail-engine.exe + Qt runtime
# -> dist/snail-windows-x64.zip
```

The packaging script finishes Qt WebEngine resource/locale copying when MSYS2
`windeployqt` stops on its optional `icudtl.dat` lookup.

### Linux (Ubuntu 24.04-family reference)

Qt 6.4+ is supported (verified on Ubuntu 24.04 with Qt 6.4.2, GCC 13.3 and
Go 1.27.5; Windows was developed against Qt 6.12.1). Install:

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake ninja-build pkg-config libasound2-dev \
  qt6-base-dev qt6-svg-dev qt6-webengine-dev qtkeychain-qt6-dev \
  libgl1-mesa-dev libxkbcommon-dev libnss3 libxcb-cursor0
# Install Go 1.27+ from https://go.dev/dl/ if the distro package is older.
```

Build and stage:

```bash
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
./build/release/bin/snail
chmod +x packaging/linux/package.sh
./packaging/linux/package.sh build/release
```

> The Linux Release build, unit tests, engine tests and offscreen launch smoke
> test were verified on Ubuntu 24.04 (Qt 6.4.2, GCC 13.3, Go 1.27.5). The
> `snail-linux-x64.tar.gz` release asset contains `snail`, `snail-engine` and
> the license/readme files; it uses the system Qt 6, Qt WebEngine, QtKeychain
> and ALSA/PipeWire runtime from the packages above rather than bundling them.

### Build options

| Option | Default | Effect |
|---|---|---|
| `SNAIL_BUILD_ENGINE` | `ON` | Build `snail-engine` next to the app |
| `SNAIL_BUILD_TESTS` | `ON` | Build the Qt Test suite and register with CTest |
| `SNAIL_SANITIZE` | `OFF` | Add ASan/UBSan on GCC/Clang builds |

First-party C++ compiles as C++23 without extensions, with `-Wall -Wextra
-Wpedantic -Werror` plus conversion/shadow/cast/null checks and Release
hardening; MSVC options are also configured.

## Tests

```bash
cd engine
go test ./internal/...
go vet ./...
go test -race ./internal/...
cd third_party/opendeezer
go test ./internal/audio -count=1
ctest --test-dir ../../build/release --output-on-failure
```

Covered: format-line composition (`FLAC · 16-bit / 44.1 kHz · 904 kbps` and no
invented MP3 values), JSON parsing, duration formatting, current-row gradient
and equalizer indicator, FFT tone/decay, strict quality gating, queue rules,
URL redaction, PCM tap safety and wrap, format/bitrate metadata, and the full
upstream audio suite.

Not automated: live Deezer authentication/playback, actual audio output, and
pixel-diff comparison against the non-file reference image. These were checked
manually through the captures above and interactive smoke tests.

## Known engine limitations

- Shared-mode output only, 16-bit stereo / 44.1 kHz; **not bit-perfect**.
- Exclusive output, bit-perfect mode, parametric EQ, MPRIS/SMTC,
  downloads/offline, podcasts/Flow/charts UI and lyrics UI are not implemented.
- Crossfade is marked experimental.

## License and provenance

AGPL-3.0. See `LICENSE` and `THIRD_PARTY_NOTICES.md`. The engine contains a
pruned, modified OpenDeezer SDK at a pinned commit; its patch list is in
`engine/third_party/opendeezer/LOCAL_PATCHES.md`. Deezer is a trademark of
Deezer S.A.; Snail is not affiliated with or endorsed by Deezer.
