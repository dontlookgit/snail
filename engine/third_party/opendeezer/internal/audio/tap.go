package audio

import (
	"encoding/binary"
	"sync/atomic"
)

// pcmTapCap is the ring capacity in interleaved samples (power of two).
// 32768 samples = 16384 stereo frames, about 371 ms at 44.1 kHz.
const pcmTapCap = 32768

// pcmTap is a lock-free single-producer/single-consumer ring of final output
// PCM. The audio callback is the only producer; it never blocks, allocates, or
// waits for the consumer. When the ring is full, new samples are dropped and
// counted so the analyser can detect a discontinuity.
type pcmTap struct {
	buf      []int16
	enabled  atomic.Bool
	writePos atomic.Uint64 // total samples published
	readPos  atomic.Uint64 // total samples consumed
	dropped  atomic.Uint64
}

func newPCMTap() *pcmTap {
	return &pcmTap{buf: make([]int16, pcmTapCap)}
}

func (t *pcmTap) setEnabled(on bool) { t.enabled.Store(on) }

// write copies little-endian s16 stereo PCM from b into the ring. It is called
// from the realtime audio callback.
func (t *pcmTap) write(b []byte) {
	// Player literals assembled by tests (and any future internal constructor)
	// may omit the optional tap; it must behave as disabled, never panic.
	if t == nil || !t.enabled.Load() || len(b) < 2 {
		return
	}
	n := len(b) / 2
	w := t.writePos.Load()
	r := t.readPos.Load()
	free := uint64(pcmTapCap) - (w - r)
	if uint64(n) > free {
		// Drop the incoming block rather than wait. The analyser will notice a
		// gap in the sample stream because the window no longer lines up.
		t.dropped.Add(uint64(n))
		return
	}
	pos := int(w & (pcmTapCap - 1))
	first := pcmTapCap - pos
	if first > n {
		first = n
	}
	for i := 0; i < first; i++ {
		t.buf[pos+i] = int16(binary.LittleEndian.Uint16(b[2*i:]))
	}
	for i := first; i < n; i++ {
		t.buf[i-first] = int16(binary.LittleEndian.Uint16(b[2*i:]))
	}
	t.writePos.Store(w + uint64(n))
}

// read copies available samples into dst and returns the number copied.
func (t *pcmTap) read(dst []int16) int {
	w := t.writePos.Load()
	r := t.readPos.Load()
	avail := w - r
	if avail == 0 || len(dst) == 0 {
		return 0
	}
	n := uint64(len(dst))
	if n > avail {
		n = avail
	}
	pos := int(r & (pcmTapCap - 1))
	first := pcmTapCap - pos
	if first > int(n) {
		first = int(n)
	}
	copy(dst, t.buf[pos:pos+first])
	if first < int(n) {
		copy(dst[first:n], t.buf[:int(n)-first])
	}
	t.readPos.Store(r + n)
	return int(n)
}

func (t *pcmTap) droppedSamples() uint64 { return t.dropped.Load() }
