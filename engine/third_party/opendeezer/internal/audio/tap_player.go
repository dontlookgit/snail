package audio

// updateInfo atomically publishes a modified copy of the source format info.
func (s *source) updateInfo(fn func(*FormatInfo)) {
	for {
		old := s.info.Load()
		if old == nil {
			return
		}
		next := *old
		fn(&next)
		if s.info.CompareAndSwap(old, &next) {
			return
		}
	}
}

// setTotalBytes records the full encoded stream length and derives the actual
// average bitrate when the duration is known.
func (s *source) setTotalBytes(total int64) {
	if total <= 0 {
		return
	}
	s.updateInfo(func(fi *FormatInfo) {
		fi.BitrateKbps = bitrateFromBytes(total, fi.DurationMS)
	})
}

// FormatInfo returns the source stream format and the active output format for
// the current track. When nothing is loaded it returns an empty value.
func (p *Player) FormatInfo() FormatInfo {
	cur := p.cur.Load()
	if cur == nil {
		return FormatInfo{OutputRate: sampleRate, OutputBitDepth: 16, OutputChannels: channels}
	}
	info := cur.info.Load()
	if info == nil {
		return FormatInfo{OutputRate: sampleRate, OutputBitDepth: 16, OutputChannels: channels}
	}
	return *info
}

// SetPCMTapEnabled enables or disables the read-only final-output PCM tap. It
// is safe to call from any goroutine. When disabled the audio callback pays a
// single atomic load and copies nothing.
func (p *Player) SetPCMTapEnabled(on bool) {
	if p.tap != nil {
		p.tap.setEnabled(on)
	}
}

// ReadPCMTap copies available interleaved stereo s16 samples from the tap into
// dst and returns the sample count. It must only be called by one consumer.
func (p *Player) ReadPCMTap(dst []int16) int {
	if p.tap == nil {
		return 0
	}
	return p.tap.read(dst)
}

// PCMTapDropped returns the number of samples dropped because the analyser did
// not drain the tap fast enough.
func (p *Player) PCMTapDropped() uint64 {
	if p.tap == nil {
		return 0
	}
	return p.tap.droppedSamples()
}
