# Local OpenDeezer patch set

This tree is a pruned copy of OpenDeezer commit
`0d652d589cab32f3ae65f633770d127286decf48` containing `go.mod`, `go.sum`,
`LICENSE`, `sdk/` and `internal/` (GUI, mobile, site and packaging trees are not
copied). The whole Snail project remains AGPL-3.0.

Changes relative to that upstream commit:

1. **Source format metadata** (`internal/audio/mediainfo.go`, `player.go`,
   `flac.go`, `sdk/player/player.go`)
   - `Player.FormatInfo()` reports codec, lossless flag, source sample rate,
     bit depth, channels, average bitrate derived from actual content length and
     duration, preview flag, and the active output PCM format.
   - FLAC header values are read from STREAMINFO without changing decode
     behaviour. Unknown values remain zero rather than being guessed.
2. **Strict quality support data** (`sdk/player`)
   - No automatic fallback is added to the SDK itself; Snail's engine inspects
     `StreamPlan` and refuses to call `Play` when the resolved format is below
     the requested tier unless the user explicitly consents.
3. **Read-only PCM tap + FFT input** (`internal/audio/tap.go`,
   `tap_player.go`, `player.go`, `sdk/player/player.go`)
   - A lock-free SPSC ring copies final output PCM after DSP. Enabling the tap
     never modifies, delays, or blocks audio; overflow drops samples.
   - `SetPCMTapEnabled`, `ReadPCMTap`, `PCMTapDropped` are exported on
     `sdk/player.Player`. The engine's FFT analyser consumes this ring.
4. **ClearPreload exported** (`sdk/player/player.go`)
   - The internal player already had this method; the SDK now exposes it so a
     queue controller can discard stale gapless preloads after queue edits.
5. **Tests** (`internal/audio/tap_test.go`, `format_info_test.go`) cover the
   tap, bitrate calculation, and format metadata.

No upstream decryption, authentication, entitlement, or streaming logic was
changed. Exclusive output, bit-perfect playback, and a native-rate PCM pipeline
are not implemented in this fork; see the root README's roadmap.
