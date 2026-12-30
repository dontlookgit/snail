package audio

import (
	"encoding/binary"
	"testing"
)

func pcm(offset, frames int) []byte {
	b := make([]byte, frames*4)
	for i := 0; i < frames*2; i++ {
		binary.LittleEndian.PutUint16(b[2*i:], uint16(int16(offset+i)))
	}
	return b
}

func TestPCMTapDisabledCopiesNothing(t *testing.T) {
	tap := newPCMTap()
	tap.write(pcm(0, 32))
	out := make([]int16, 64)
	if n := tap.read(out); n != 0 {
		t.Fatalf("disabled tap returned %d samples", n)
	}
}

func TestPCMTapRoundTripAndDoesNotMutateInput(t *testing.T) {
	tap := newPCMTap()
	tap.setEnabled(true)
	in := pcm(10, 64)
	before := append([]byte(nil), in...)
	tap.write(in)
	for i := range in {
		if in[i] != before[i] {
			t.Fatalf("input byte %d mutated by tap", i)
		}
	}
	out := make([]int16, 256)
	n := tap.read(out)
	if n != 128 {
		t.Fatalf("read %d samples, want 128", n)
	}
	for i := 0; i < n; i++ {
		if out[i] != int16(10+i) {
			t.Fatalf("sample %d = %d, want %d", i, out[i], 10+i)
		}
	}
	if n := tap.read(out); n != 0 {
		t.Fatalf("second read returned %d, want 0", n)
	}
}

func TestPCMTapWrapsAroundRing(t *testing.T) {
	tap := newPCMTap()
	tap.setEnabled(true)
	out := make([]int16, pcmTapCap)
	// Fill and drain repeatedly so the write index crosses the ring boundary.
	for round := 0; round < 6; round++ {
		block := pcm(round*100, 2000)
		tap.write(block)
		read := 0
		for read < 4000 {
			want := 4000 - read
			if want > len(out) {
				want = len(out)
			}
			n := tap.read(out[:want])
			if n == 0 {
				t.Fatalf("round %d: tap unexpectedly empty at %d", round, read)
			}
			for i := 0; i < n; i++ {
				if out[i] != int16(round*100+read+i) {
					t.Fatalf("round %d sample %d = %d, want %d", round, read+i, out[i], round*100+read+i)
				}
			}
			read += n
		}
	}
}

func TestPCMTapDropsWhenFullWithoutBlocking(t *testing.T) {
	tap := newPCMTap()
	tap.setEnabled(true)
	// pcm(frames) emits two samples per frame, so cap/8 frames == cap/4 samples.
	block := pcm(0, pcmTapCap/8)
	for i := 0; i < 8; i++ {
		tap.write(block)
	}
	if got := tap.droppedSamples(); got != uint64(pcmTapCap) {
		t.Fatalf("dropped %d samples, want %d", got, pcmTapCap)
	}
	out := make([]int16, pcmTapCap+10)
	if n := tap.read(out); n != pcmTapCap {
		t.Fatalf("ring holds %d samples, want %d", n, pcmTapCap)
	}
}
