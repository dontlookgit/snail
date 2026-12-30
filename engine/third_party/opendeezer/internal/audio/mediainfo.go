package audio

import (
	"math"
	"strings"

	"github.com/Cycl0o0/OpenDeezer/v4/internal/deezer"
)

// FormatInfo describes both the resolved source stream and the PCM format the
// current output backend is actually playing. Source fields are discovered
// from stream headers / measured byte counts; unknown values stay zero.
type FormatInfo struct {
	RawFormat      string
	Codec          string
	Lossless       bool
	SampleRate     int
	BitDepth       int
	Channels       int
	BitrateKbps    int
	Preview        bool
	DurationMS     int64
	OutputRate     int
	OutputBitDepth int
	OutputChannels int
}

func codecFromFormat(raw string) (codec string, lossless bool) {
	u := strings.ToUpper(strings.TrimSpace(raw))
	switch {
	case strings.Contains(u, "FLAC"):
		return "flac", true
	case strings.Contains(u, "MP3"):
		return "mp3", false
	default:
		return strings.ToLower(u), false
	}
}

func bitrateFromBytes(totalBytes, durationMS int64) int {
	if totalBytes <= 0 || durationMS <= 0 {
		return 0
	}
	// bits / millisecond == kilobits / second.
	return int(math.Round(float64(totalBytes) * 8 / float64(durationMS)))
}

func newFormatInfo(plan *deezer.StreamPlan, durationMS int64) FormatInfo {
	codec, lossless := codecFromFormat(plan.Format)
	return FormatInfo{
		RawFormat:      plan.Format,
		Codec:          codec,
		Lossless:       lossless,
		Preview:        plan.Preview,
		DurationMS:     durationMS,
		OutputRate:     sampleRate,
		OutputBitDepth: 16,
		OutputChannels: channels,
	}
}
