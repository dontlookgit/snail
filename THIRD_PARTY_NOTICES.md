# Third-party notices

Snail is licensed under the GNU Affero General Public License v3.0 (see
`LICENSE`). It is an unofficial client and is not affiliated with Deezer.

## OpenDeezer SDK (modified)

- Project: https://github.com/Cycl0o0/OpenDeezer
- Upstream commit copied into `engine/third_party/opendeezer`:
  `0d652d589cab32f3ae65f633770d127286decf48` (v4 era)
- License: GNU AGPL-3.0 (`engine/third_party/opendeezer/LICENSE`)
- Local modifications are listed in
  `engine/third_party/opendeezer/LOCAL_PATCHES.md`.

## Qt 6

- Project: https://www.qt.io/
- Modules used: Qt Core, Gui, Widgets, Network, Svg, WebEngineWidgets (including
  Qt WebEngine / Chromium components), Test.
- License options include LGPL-3.0/GPL-3.0; the MSYS2 packages used for
  development are built with the open-source options. Runtime DLLs and WebEngine
  resources are deployed unmodified by `windeployqt`.

## QtKeychain

- Project: https://github.com/frankosterfeld/qtkeychain
- License: BSD-3-Clause (see the package's license files in the deployed
  runtime).

## Go modules

The engine links Go modules pinned in `engine/go.mod` / `engine/go.sum`,
including `github.com/gen2brain/malgo`, `github.com/mewkiz/flac`,
`github.com/hajimehoshi/go-mp3`, `golang.org/x/crypto` and related
dependencies. Their license texts are available from the module cache and
upstream repositories.

## Icons and theme

The SVG icons in `resources/icons` and the QSS theme were authored for Snail.
