// Package spectrum turns final-output PCM into a small set of smoothed
// logarithmic frequency bands for the frontend visualizer.
package spectrum

import "math"

const (
	// WindowSize is the FFT analysis window (2048 frames at 44.1 kHz, ~46 ms).
	WindowSize = 2048
	// HopSize is how many frames are discarded between successive FFTs.
	HopSize = 1024
	// BandCount is the number of bars sent to the UI.
	BandCount = 56
	minHz     = 40.0
	maxHz     = 16000.0
	minDB     = -70.0
	maxDB     = -8.0
)

// Analyzer is not safe for concurrent use; the engine owns one and calls it
// from its spectrum goroutine only.
type Analyzer struct {
	sampleRate int
	pending    []float64
	bands      []float64
	hann       []float64
	bandLo     []int
	bandHi     []int
	re         []float64
	im         []float64
}

// New creates an analyser for the given output sample rate.
func New(sampleRate int) *Analyzer {
	if sampleRate <= 0 {
		sampleRate = 44100
	}
	a := &Analyzer{
		sampleRate: sampleRate,
		pending:    make([]float64, 0, WindowSize+HopSize),
		bands:      make([]float64, BandCount),
		hann:       make([]float64, WindowSize),
		bandLo:     make([]int, BandCount),
		bandHi:     make([]int, BandCount),
		re:         make([]float64, WindowSize),
		im:         make([]float64, WindowSize),
	}
	for i := range a.hann {
		a.hann[i] = 0.5 * (1 - math.Cos(2*math.Pi*float64(i)/float64(WindowSize-1)))
	}
	binHz := float64(sampleRate) / float64(WindowSize)
	edge := func(freq float64) int {
		b := int(math.Round(freq / binHz))
		if b < 1 {
			b = 1
		}
		if b > WindowSize/2-1 {
			b = WindowSize/2 - 1
		}
		return b
	}
	for b := 0; b < BandCount; b++ {
		t0 := float64(b) / float64(BandCount)
		t1 := float64(b+1) / float64(BandCount)
		f0 := minHz * math.Pow(maxHz/minHz, t0)
		f1 := minHz * math.Pow(maxHz/minHz, t1)
		lo := edge(f0)
		hi := edge(f1)
		if hi < lo {
			hi = lo
		}
		a.bandLo[b], a.bandHi[b] = lo, hi
	}
	return a
}

// Push consumes interleaved stereo s16 samples. When enough new samples have
// accumulated it computes one FFT and returns a copy of the current bands.
func (a *Analyzer) Push(samples []int16) []float64 {
	frames := len(samples) / 2
	for i := 0; i < frames; i++ {
		// Downmix to mono; scaling by 1/32768 normalises full-scale to 1.0.
		a.pending = append(a.pending, (float64(samples[2*i])+float64(samples[2*i+1]))/65536.0)
	}
	var out []float64
	for len(a.pending) >= WindowSize {
		a.analyse(a.pending[:WindowSize])
		copy(a.pending, a.pending[HopSize:])
		a.pending = a.pending[:len(a.pending)-HopSize]
		out = a.Bands()
	}
	return out
}

// Bands returns a copy of the current smoothed band values (0..1).
func (a *Analyzer) Bands() []float64 {
	out := make([]float64, BandCount)
	copy(out, a.bands)
	return out
}

// Silence decays the bars towards zero and returns the new levels. Used while
// paused/stopped so no stale bars remain frozen on screen.
func (a *Analyzer) Silence() []float64 {
	for i, v := range a.bands {
		v *= 0.80
		if v < 0.002 {
			v = 0
		}
		a.bands[i] = v
	}
	return a.Bands()
}

func (a *Analyzer) analyse(window []float64) {
	n := WindowSize
	mean := 0.0
	for i := 0; i < n; i++ {
		mean += window[i]
	}
	mean /= float64(n)
	for i := 0; i < n; i++ {
		a.re[i] = (window[i] - mean) * a.hann[i]
		a.im[i] = 0
	}
	a.fft()
	for b := 0; b < BandCount; b++ {
		peak := 0.0
		for k := a.bandLo[b]; k <= a.bandHi[b]; k++ {
			mag := math.Hypot(a.re[k], a.im[k]) * 4 / float64(n) // Hann coherent gain = 0.5
			if mag > peak {
				peak = mag
			}
		}
		db := 20 * math.Log10(peak+1e-12)
		level := (db - minDB) / (maxDB - minDB)
		level = clamp01(level)
		level = math.Pow(level, 1.35)
		// Fast attack, slow release for a lively but readable visualizer.
		if level > a.bands[b] {
			a.bands[b] = a.bands[b]*0.35 + level*0.65
		} else {
			a.bands[b] = a.bands[b]*0.86 + level*0.14
		}
		a.bands[b] = clamp01(a.bands[b])
	}
}

func clamp01(v float64) float64 {
	if v < 0 {
		return 0
	}
	if v > 1 {
		return 1
	}
	return v
}

// fft is an in-place iterative radix-2 Cooley-Tukey FFT on a.re/a.im.
func (a *Analyzer) fft() {
	n := WindowSize
	// Bit-reversal permutation.
	for i, j := 1, 0; i < n; i++ {
		bit := n >> 1
		for ; j&bit != 0; bit >>= 1 {
			j ^= bit
		}
		j ^= bit
		if i < j {
			a.re[i], a.re[j] = a.re[j], a.re[i]
			a.im[i], a.im[j] = a.im[j], a.im[i]
		}
	}
	for length := 2; length <= n; length <<= 1 {
		ang := -2 * math.Pi / float64(length)
		wRe, wIm := math.Cos(ang), math.Sin(ang)
		half := length / 2
		for i := 0; i < n; i += length {
			curRe, curIm := 1.0, 0.0
			for k := 0; k < half; k++ {
				uRe, uIm := a.re[i+k], a.im[i+k]
				vRe := a.re[i+k+half]*curRe - a.im[i+k+half]*curIm
				vIm := a.re[i+k+half]*curIm + a.im[i+k+half]*curRe
				a.re[i+k] = uRe + vRe
				a.im[i+k] = uIm + vIm
				a.re[i+k+half] = uRe - vRe
				a.im[i+k+half] = uIm - vIm
				curRe, curIm = curRe*wRe-curIm*wIm, curRe*wIm+curIm*wRe
			}
		}
	}
}
