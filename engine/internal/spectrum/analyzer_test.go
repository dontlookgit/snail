package spectrum

import (
	"math"
	"testing"
)

func feedTone(a *Analyzer, hz float64, frames int) []float64 {
	samples := make([]int16, frames*2)
	for i := 0; i < frames; i++ {
		v := int16(16000 * math.Sin(2*math.Pi*hz*float64(i)/44100))
		samples[2*i] = v
		samples[2*i+1] = v
	}
	return a.Push(samples)
}

func TestToneProducesPeakInExpectedBand(t *testing.T) {
	a := New(44100)
	// Feed enough frames for several analysis windows so smoothing settles.
	var bands []float64
	for i := 0; i < 6; i++ {
		bands = feedTone(a, 1000, 1024)
	}
	if len(bands) != BandCount {
		t.Fatalf("got %d bands, want %d", len(bands), BandCount)
	}
	peak := 0
	for i := 1; i < len(bands); i++ {
		if bands[i] > bands[peak] {
			peak = i
		}
	}
	// 1 kHz sits near a log-band edge and FFT bins straddle it, so either the
	// containing band or an immediate neighbour may carry the peak.
	expected := 0
	lo := minHz * math.Pow(maxHz/minHz, float64(expected)/BandCount)
	hi := minHz * math.Pow(maxHz/minHz, float64(expected+1)/BandCount)
	for expected < BandCount-1 && 1000 > hi {
		expected++
		lo = minHz * math.Pow(maxHz/minHz, float64(expected)/BandCount)
		hi = minHz * math.Pow(maxHz/minHz, float64(expected+1)/BandCount)
	}
	if !(lo <= 1000 && 1000 <= hi) {
		t.Fatalf("test setup: 1 kHz not inside any band (got %.0f..%.0f)", lo, hi)
	}
	if peak < expected-1 || peak > expected+1 {
		t.Fatalf("1 kHz tone peaked at band %d; expected band %d or adjacent", peak, expected)
	}
	if bands[peak] < 0.55 {
		t.Fatalf("expected a visible peak, got band %d = %v", peak, bands[peak])
	}
}

func TestSilenceDecaysToZero(t *testing.T) {
	a := New(44100)
	for i := 0; i < 6; i++ {
		feedTone(a, 440, 1024)
	}
	for i := 0; i < 100; i++ {
		a.Silence()
	}
	for i, v := range a.Bands() {
		if v != 0 {
			t.Fatalf("band %d did not decay to zero: %v", i, v)
		}
	}
}

func TestLowFrequencyToneDoesNotPanic(t *testing.T) {
	a := New(48000)
	bins := feedTone(a, 82.4, 4096)
	if len(bins) == 0 {
		t.Fatal("expected analysis output")
	}
}
