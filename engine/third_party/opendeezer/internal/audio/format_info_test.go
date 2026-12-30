package audio

import (
	"math"
	"testing"

	"github.com/Cycl0o0/OpenDeezer/v4/internal/deezer"
)

func TestCodecFromFormat(t *testing.T) {
	if c, l := codecFromFormat("FLAC"); c != "flac" || !l {
		t.Fatalf("FLAC: %q %v", c, l)
	}
	if c, l := codecFromFormat("MP3_320"); c != "mp3" || l {
		t.Fatalf("MP3_320: %q %v", c, l)
	}
}

func TestBitrateFromBytes(t *testing.T) {
	// 5,000,000 bytes over 200 seconds = 200 kbps.
	if got := bitrateFromBytes(5_000_000, 200_000); got != 200 {
		t.Fatalf("got %d kbps, want 200", got)
	}
	if got := bitrateFromBytes(0, 1000); got != 0 {
		t.Fatalf("unknown bytes should give 0, got %d", got)
	}
}

func TestFormatInfoStartsUnknownAndUpdates(t *testing.T) {
	plan := &deezer.StreamPlan{Format: "FLAC", Encrypted: true}
	fi := newFormatInfo(plan, 180_000)
	if !fi.Lossless || fi.Codec != "flac" || fi.SampleRate != 0 || fi.BitrateKbps != 0 {
		t.Fatalf("unexpected initial info: %+v", fi)
	}
	if fi.OutputRate != 44100 || fi.OutputBitDepth != 16 {
		t.Fatalf("unexpected output defaults: %+v", fi)
	}
	src := &source{}
	src.info.Store(&fi)
	src.setTotalBytes(4_500_000) // 4.5 MB over 180 s = 200 kbps
	src.updateInfo(func(f *FormatInfo) { f.SampleRate = 44100; f.BitDepth = 16; f.Channels = 2 })
	got := *src.info.Load()
	if got.BitrateKbps != 200 || got.SampleRate != 44100 || got.BitDepth != 16 || got.Channels != 2 {
		t.Fatalf("unexpected updated info: %+v", got)
	}
	if math.Abs(float64(got.BitrateKbps)-200) > 0.1 {
		t.Fatal("bitrate rounding drifted")
	}
}
