package engine

import (
	"context"
	"math/rand/v2"
	"strings"
	"sync/atomic"
	"time"

	dz "github.com/Cycl0o0/OpenDeezer/v4/sdk/deezer"
	"github.com/Cycl0o0/OpenDeezer/v4/sdk/player"

	"snail/engine/internal/protocol"
	"snail/engine/internal/spectrum"
)

const (
	phaseStopped = "stopped"
	phaseLoading = "loading"
	phasePlaying = "playing"
	phasePaused  = "paused"
	phaseErrored = "errored"

	repeatOff = "off"
	repeatAll = "all"
	repeatOne = "one"
)

type cmdResult struct {
	value any
	err   *protocol.Error
}

type command struct {
	op     string
	params []byte
	reply  chan cmdResult
}

type resolveResult struct {
	gen        uint64
	index      int
	target     int
	plan       *dz.StreamPlan
	err        error
	forPreload bool
}

type Controller struct {
	eng *Engine
	p   *player.Player

	cmds       chan command
	finishedCh chan struct{}
	resolveCh  chan resolveResult
	quit       chan struct{}
	done       chan struct{}

	// ---- actor-owned state ----
	queue       []TrackDTO
	index       int
	shuffle     bool
	repeat      string
	phase       string
	hasApplied  bool
	generation  uint64
	startFlight bool
	lastErrCode string
	lastErrMsg  string
	format      *FormatDTO

	// Per-attempt explicit consent flags for the in-flight start generation.
	pendingAllowLower   bool
	pendingAllowPreview bool

	preloadReadyIndex   int
	preloadReadyGen     uint64
	preloadPendingIdx   int
	preloadPendingGen   uint64
	hasPreloadPending   bool
	preloadBlockedIndex int
	preloadBlockedGen   uint64

	gapless         bool
	replayGain      bool
	crossfadeMS     int
	spectrumEnabled bool
	outputDevice    string

	analyzer         *spectrum.Analyzer
	tapBuf           []int16
	spectrumInit     []float64
	spectrumIdleSent bool

	// Atomics readable by other engine components.
	spectrumOn atomic.Bool
}

func newController(e *Engine, p *player.Player) *Controller {
	c := &Controller{
		eng:                 e,
		p:                   p,
		cmds:                make(chan command, 64),
		finishedCh:          make(chan struct{}, 1),
		resolveCh:           make(chan resolveResult, 16),
		quit:                make(chan struct{}),
		done:                make(chan struct{}),
		repeat:              repeatOff,
		phase:               phaseStopped,
		index:               -1,
		preloadReadyIndex:   -1,
		preloadPendingIdx:   -1,
		preloadBlockedIndex: -1,
		gapless:             true,
		replayGain:          false,
		spectrumEnabled:     false,
		analyzer:            spectrum.New(44100),
		tapBuf:              make([]int16, 4096),
	}
	c.spectrumInit = make([]float64, spectrum.BandCount)
	p.SetOnFinish(func() {
		select {
		case c.finishedCh <- struct{}{}:
		default:
		}
	})
	go c.loop()
	return c
}

// Close stops the actor and closes the audio device.
func (c *Controller) Close() {
	select {
	case <-c.quit:
	default:
		close(c.quit)
	}
	<-c.done
}

// ---- command entry points ----

// Handle executes a playback/queue/settings request through the actor.
func (c *Controller) Handle(ctx context.Context, req protocol.Request) (any, *protocol.Error) {
	reply := make(chan cmdResult, 1)
	cmd := command{op: req.Method, params: req.Params, reply: reply}
	select {
	case c.cmds <- cmd:
	case <-ctx.Done():
		return nil, protocol.NewError("cancelled", "The request was cancelled.", false)
	case <-c.done:
		return nil, protocol.NewError("engine_stopped", "The audio engine is not running.", true)
	}
	select {
	case r := <-reply:
		return r.value, r.err
	case <-ctx.Done():
		return nil, protocol.NewError("cancelled", "The request was cancelled.", false)
	case <-c.done:
		return nil, protocol.NewError("engine_stopped", "The audio engine is not running.", true)
	}
}

func (c *Controller) internal(op string) {
	reply := make(chan cmdResult, 1)
	select {
	case c.cmds <- command{op: op, reply: reply}:
	case <-c.done:
		return
	}
	select {
	case <-reply:
	case <-c.done:
	}
}

// PublishAll re-emits both state and queue (after auth/quality changes).
func (c *Controller) PublishAll() {
	c.internal("internal.publishAll")
}

// PublishState re-emits the state snapshot.
func (c *Controller) PublishState() {
	c.internal("internal.publishState")
}

// ResetForAccountChange stops playback and clears the queue.
func (c *Controller) ResetForAccountChange() {
	c.internal("internal.reset")
}

// SpectrumEnabled reports whether the visualizer tap is active.
func (c *Controller) SpectrumEnabled() bool { return c.spectrumOn.Load() }

// ---- actor loop ----

func (c *Controller) loop() {
	defer close(c.done)
	stateTick := time.NewTicker(200 * time.Millisecond)
	spectrumTick := time.NewTicker(33 * time.Millisecond)
	defer stateTick.Stop()
	defer spectrumTick.Stop()
	c.p.SetPCMTapEnabled(false)
	for {
		select {
		case <-c.quit:
			c.pausePreload()
			c.p.SetPCMTapEnabled(false)
			c.p.Stop()
			c.p.Close()
			return
		case cmd := <-c.cmds:
			value, rpcErr := c.execute(cmd)
			if cmd.reply != nil {
				cmd.reply <- cmdResult{value: value, err: rpcErr}
			}
		case res := <-c.resolveCh:
			c.onResolved(res)
		case <-c.finishedCh:
			c.onFinished()
		case <-stateTick.C:
			c.onStateTick()
		case <-spectrumTick.C:
			c.onSpectrumTick()
		}
	}
}

func (c *Controller) execute(cmd command) (any, *protocol.Error) {
	switch cmd.op {
	case "internal.publishAll":
		c.emitQueue()
		c.emitState()
		return nil, nil
	case "internal.publishState":
		c.emitState()
		return nil, nil
	case "internal.reset":
		c.stopAndClearQueue()
		return nil, nil
	case "playback.snapshot":
		return SnapshotDTO{State: c.buildState(), Queue: c.queueCopy(), Index: c.index}, nil
	case "player.playTracks":
		return c.cmdPlayTracks(cmd.params)
	case "player.play":
		return c.cmdPlay(cmd.params)
	case "player.pause":
		if c.phase == phasePlaying {
			c.p.Pause()
			c.phase = phasePaused
			c.emitState()
		}
		return c.okState(), nil
	case "player.resume":
		if c.phase == phasePaused {
			c.p.Resume()
			c.phase = phasePlaying
			c.emitState()
		}
		return c.okState(), nil
	case "player.togglePause":
		switch c.phase {
		case phasePlaying, phaseLoading:
			if c.p.State() == player.Playing {
				c.p.Pause()
				c.phase = phasePaused
				c.emitState()
			}
		case phasePaused:
			c.p.Resume()
			c.phase = phasePlaying
			c.emitState()
		default:
			if len(c.queue) > 0 && c.index >= 0 && c.index < len(c.queue) {
				c.startTrack(c.index, false, false)
			}
		}
		return c.okState(), nil
	case "player.stop":
		c.stopPlayback()
		return c.okState(), nil
	case "player.next":
		c.cmdNext()
		return c.okState(), nil
	case "player.prev":
		c.cmdPrev()
		return c.okState(), nil
	case "player.seek":
		var p struct {
			PositionMS int64 `json:"positionMs"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		if c.hasApplied || c.phase == phasePaused {
			c.p.SeekMS(p.PositionMS)
			c.emitState()
		}
		return c.okState(), nil
	case "player.volume":
		var p struct {
			Value float64 `json:"value"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		c.p.SetVolume(p.Value)
		c.emitState()
		return c.okState(), nil
	case "player.shuffle":
		var p struct {
			On bool `json:"on"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		c.setShuffle(p.On)
		return c.okState(), nil
	case "player.repeat":
		var p struct {
			Mode string `json:"mode"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		if p.Mode != repeatOff && p.Mode != repeatAll && p.Mode != repeatOne {
			return nil, protocol.NewError("invalid_params", "Repeat mode must be off, all, or one.", false)
		}
		c.setRepeat(p.Mode)
		return c.okState(), nil
	case "settings.set":
		return c.cmdSettings(cmd.params)
	case "queue.addNext":
		var p struct {
			Track TrackDTO `json:"track"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		t, pe := sanitizeTrack(p.Track)
		if pe != nil {
			return nil, pe
		}
		if len(c.queue) == 0 || c.index < 0 {
			c.queue = []TrackDTO{t}
			c.index = 0
		} else {
			at := c.index + 1
			c.queue = append(c.queue, TrackDTO{})
			copy(c.queue[at+1:], c.queue[at:])
			c.queue[at] = t
		}
		c.invalidatePreloadForQueueEdit()
		c.emitQueue()
		c.emitState()
		return c.okState(), nil
	case "queue.addLast":
		var p struct {
			Track TrackDTO `json:"track"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		t, pe := sanitizeTrack(p.Track)
		if pe != nil {
			return nil, pe
		}
		c.queue = append(c.queue, t)
		if c.index < 0 {
			c.index = 0
		}
		c.invalidatePreloadForQueueEdit()
		c.emitQueue()
		c.emitState()
		return c.okState(), nil
	case "queue.jump":
		var p struct {
			Index            int  `json:"index"`
			AllowLowerOnce   bool `json:"allowLowerOnce"`
			AllowPreviewOnce bool `json:"allowPreviewOnce"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		if p.Index < 0 || p.Index >= len(c.queue) {
			return nil, protocol.NewError("invalid_params", "Queue index is out of range.", false)
		}
		c.index = p.Index
		c.startTrack(c.index, p.AllowLowerOnce, p.AllowPreviewOnce)
		c.emitQueue()
		return c.okState(), nil
	case "queue.remove":
		var p struct {
			Index int `json:"index"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		if p.Index < 0 || p.Index >= len(c.queue) {
			return nil, protocol.NewError("invalid_params", "Queue index is out of range.", false)
		}
		c.cmdQueueRemove(p.Index)
		return c.okState(), nil
	case "queue.move":
		var p struct {
			From int `json:"from"`
			To   int `json:"to"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		if p.From < 0 || p.From >= len(c.queue) || p.To < 0 || p.To >= len(c.queue) {
			return nil, protocol.NewError("invalid_params", "Queue index is out of range.", false)
		}
		c.cmdQueueMove(p.From, p.To)
		return c.okState(), nil
	case "queue.clear":
		c.stopAndClearQueue()
		return c.okState(), nil
	case "audio.devices":
		devs, err := c.p.Devices()
		if err != nil {
			return nil, protocol.NewError("audio_error", "Could not list audio output devices.", true)
		}
		out := make([]DeviceDTO, 0, len(devs))
		for _, d := range devs {
			out = append(out, DeviceDTO{ID: d.ID, Name: d.Name, IsDefault: d.IsDefault})
		}
		return map[string]any{"devices": out, "current": c.p.CurrentDevice()}, nil
	case "audio.setDevice":
		var p struct {
			ID string `json:"id"`
		}
		if pe := protocol.DecodeParams(cmd.params, &p); pe != nil {
			return nil, pe
		}
		wasPlaying := c.phase == phasePlaying
		if err := c.p.SetDevice(p.ID); err != nil {
			return nil, protocol.NewError("audio_error", "Could not switch audio output device.", true)
		}
		if wasPlaying {
			c.p.Resume()
		}
		c.emitState()
		return c.okState(), nil
	case "eq.get":
		return c.eqDTO(), nil
	case "eq.set":
		return c.cmdEQSet(cmd.params)
	default:
		return nil, protocol.NewError("unknown_method", "Unknown engine method: "+cmd.op, false)
	}
}

func (c *Controller) okState() any {
	return map[string]any{"ok": true, "state": c.buildState()}
}

func (c *Controller) emit(event string, data any) { c.eng.emit(event, data) }

func (c *Controller) emitState() { c.emit("player.state", c.buildState()) }

func (c *Controller) emitQueue() {
	c.emit("queue.changed", QueueDTO{Queue: c.queueCopy(), Index: c.index})
}

func (c *Controller) queueCopy() []TrackDTO {
	out := make([]TrackDTO, len(c.queue))
	copy(out, c.queue)
	return out
}

func (c *Controller) currentTrack() *TrackDTO {
	if c.index < 0 || c.index >= len(c.queue) {
		return nil
	}
	t := c.queue[c.index]
	return &t
}

func (c *Controller) expectedNextIndex() (int, bool) {
	if len(c.queue) == 0 || c.index < 0 || c.index >= len(c.queue) {
		return 0, false
	}
	if c.repeat == repeatOne {
		// Natural repeat-one restarts the same track; it is handled on finish,
		// not by preloading the same source.
		return 0, false
	}
	if c.index+1 < len(c.queue) {
		return c.index + 1, true
	}
	if c.repeat == repeatAll && len(c.queue) > 0 {
		return 0, true
	}
	return 0, false
}

func (c *Controller) prevIndex() (int, bool) {
	if len(c.queue) == 0 || c.index <= 0 {
		if c.repeat == repeatAll && len(c.queue) > 0 {
			return len(c.queue) - 1, true
		}
		return 0, false
	}
	return c.index - 1, true
}

// ---- state construction ----

func (c *Controller) buildState() PlaybackStateDTO {
	s := PlaybackStateDTO{
		State:            c.phase,
		PositionMS:       c.p.PositionMS(),
		DurationMS:       c.p.DurationMS(),
		Track:            c.currentTrack(),
		Index:            c.index,
		QueueLength:      len(c.queue),
		Shuffle:          c.shuffle,
		Repeat:           c.repeat,
		Volume:           c.p.Volume(),
		QualityRequested: c.eng.qualitySnapshot().level,
		Error:            c.lastErrMsg,
		ErrorCode:        c.lastErrCode,
		Gapless:          c.gapless,
		ReplayGain:       c.replayGain,
		CrossfadeMS:      c.crossfadeMS,
		SpectrumEnabled:  c.spectrumEnabled,
		OutputDeviceID:   c.p.CurrentDevice(),
	}
	if s.DurationMS == 0 && s.Track != nil {
		s.DurationMS = s.Track.DurationMS
	}
	if c.format != nil {
		f := *c.format
		s.Format = &f
	}
	if next, ok := c.expectedNextIndex(); ok {
		s.HasNext = true
		_ = next
	}
	if _, ok := c.prevIndex(); ok {
		s.HasPrevious = true
	}
	if s.PositionMS > 3000 || c.index > 0 {
		s.HasPrevious = true
	}
	return s
}

func (c *Controller) emitSpectrum(bins []float64) {
	if bins == nil {
		bins = c.spectrumInit
	}
	c.emit("spectrum.frame", map[string]any{"bins": bins, "bands": len(bins)})
}

// ---- transport / queue commands ----

func (c *Controller) cmdPlayTracks(raw []byte) (any, *protocol.Error) {
	var p struct {
		Tracks           []TrackDTO `json:"tracks"`
		StartIndex       int        `json:"startIndex"`
		AllowLowerOnce   bool       `json:"allowLowerOnce"`
		AllowPreviewOnce bool       `json:"allowPreviewOnce"`
	}
	if pe := protocol.DecodeParams(raw, &p); pe != nil {
		return nil, pe
	}
	if len(p.Tracks) == 0 {
		return nil, protocol.NewError("invalid_params", "At least one track is required.", false)
	}
	if len(p.Tracks) > 20000 {
		return nil, protocol.NewError("invalid_params", "The queue is too large.", false)
	}
	if p.StartIndex < 0 || p.StartIndex >= len(p.Tracks) {
		return nil, protocol.NewError("invalid_params", "Start index is out of range.", false)
	}
	queue := make([]TrackDTO, 0, len(p.Tracks))
	for _, t := range p.Tracks {
		clean, pe := sanitizeTrack(t)
		if pe != nil {
			return nil, pe
		}
		queue = append(queue, clean)
	}
	c.queue = queue
	c.index = p.StartIndex
	if c.shuffle {
		c.shuffleUpcoming()
	}
	c.startTrack(c.index, p.AllowLowerOnce, p.AllowPreviewOnce)
	c.emitQueue()
	return c.okState(), nil
}

func (c *Controller) cmdPlay(raw []byte) (any, *protocol.Error) {
	var p struct {
		Index            *int `json:"index"`
		AllowLowerOnce   bool `json:"allowLowerOnce"`
		AllowPreviewOnce bool `json:"allowPreviewOnce"`
	}
	if pe := protocol.DecodeParams(raw, &p); pe != nil {
		return nil, pe
	}
	if p.Index != nil {
		if *p.Index < 0 || *p.Index >= len(c.queue) {
			return nil, protocol.NewError("invalid_params", "Queue index is out of range.", false)
		}
		c.index = *p.Index
		c.emitQueue()
	}
	if len(c.queue) == 0 || c.index < 0 || c.index >= len(c.queue) {
		return nil, protocol.NewError("empty_queue", "There is nothing in the queue.", false)
	}
	c.startTrack(c.index, p.AllowLowerOnce, p.AllowPreviewOnce)
	return c.okState(), nil
}

func (c *Controller) cmdNext() {
	if c.index < 0 || c.index >= len(c.queue) {
		return
	}
	// Manual Next advances even in repeat-one; repeat-one only affects the
	// natural end-of-track transition.
	next := -1
	if c.index+1 < len(c.queue) {
		next = c.index + 1
	} else if c.repeat == repeatAll || c.repeat == repeatOne {
		next = 0
	}
	if next >= 0 {
		c.startTrack(next, false, false)
		c.emitQueue()
		return
	}
	c.stopPlayback()
}

func (c *Controller) cmdPrev() {
	if c.hasApplied && c.p.PositionMS() > 3000 {
		c.p.SeekMS(0)
		c.emitState()
		return
	}
	if prev, ok := c.prevIndex(); ok {
		c.startTrack(prev, false, false)
		c.emitQueue()
		return
	}
	if c.hasApplied {
		c.p.SeekMS(0)
		c.emitState()
	}
}

func (c *Controller) setShuffle(on bool) {
	if c.shuffle == on {
		return
	}
	c.shuffle = on
	if on {
		c.shuffleUpcoming()
	}
	c.invalidatePreloadForQueueEdit()
	c.emitQueue()
	c.emitState()
}

func (c *Controller) shuffleUpcoming() {
	if c.index < 0 || c.index+1 >= len(c.queue) {
		return
	}
	up := c.queue[c.index+1:]
	rand.Shuffle(len(up), func(i, j int) { up[i], up[j] = up[j], up[i] })
}

func (c *Controller) setRepeat(mode string) {
	if c.repeat == mode {
		return
	}
	c.repeat = mode
	c.invalidatePreloadForQueueEdit()
	c.emitState()
}

func (c *Controller) cmdQueueRemove(at int) {
	if at < c.index {
		c.queue = append(c.queue[:at], c.queue[at+1:]...)
		c.index--
		c.invalidatePreloadForQueueEdit()
		c.emitQueue()
		c.emitState()
		return
	}
	if at == c.index {
		if len(c.queue) == 1 {
			c.stopAndClearQueue()
			return
		}
		c.queue = append(c.queue[:at], c.queue[at+1:]...)
		if c.index >= len(c.queue) {
			c.index = len(c.queue) - 1
		}
		c.emitQueue()
		c.startTrack(c.index, false, false)
		return
	}
	c.queue = append(c.queue[:at], c.queue[at+1:]...)
	c.invalidatePreloadForQueueEdit()
	c.emitQueue()
	c.emitState()
}

func (c *Controller) cmdQueueMove(from, to int) {
	if from == to {
		return
	}
	track := c.queue[from]
	c.queue = append(c.queue[:from], c.queue[from+1:]...)
	c.queue = append(c.queue, TrackDTO{})
	copy(c.queue[to+1:], c.queue[to:])
	c.queue[to] = track
	if from == c.index {
		c.index = to
	} else if from < c.index && to >= c.index {
		c.index--
	} else if from > c.index && to <= c.index {
		c.index++
	}
	c.invalidatePreloadForQueueEdit()
	c.emitQueue()
	c.emitState()
}

func (c *Controller) cmdSettings(raw []byte) (any, *protocol.Error) {
	var p struct {
		Gapless         *bool `json:"gapless"`
		ReplayGain      *bool `json:"replayGain"`
		CrossfadeMS     *int  `json:"crossfadeMs"`
		SpectrumEnabled *bool `json:"spectrumEnabled"`
		AllowPreview    *bool `json:"allowPreview"`
	}
	if pe := protocol.DecodeParams(raw, &p); pe != nil {
		return nil, pe
	}
	preloadRelevant := false
	if p.Gapless != nil {
		c.gapless = *p.Gapless
		c.p.SetGapless(c.gapless)
		preloadRelevant = true
	}
	if p.ReplayGain != nil {
		c.replayGain = *p.ReplayGain
		c.p.SetReplayGain(c.replayGain)
	}
	if p.CrossfadeMS != nil {
		v := *p.CrossfadeMS
		if v < 0 {
			v = 0
		}
		if v > 30000 {
			v = 30000
		}
		c.crossfadeMS = v
		c.p.SetCrossfadeMS(v)
		preloadRelevant = true
	}
	if p.SpectrumEnabled != nil {
		c.spectrumEnabled = *p.SpectrumEnabled
		c.spectrumOn.Store(c.spectrumEnabled)
		c.p.SetPCMTapEnabled(c.spectrumEnabled)
		c.spectrumIdleSent = false
		if c.spectrumEnabled {
			c.emitSpectrum(make([]float64, spectrum.BandCount))
		}
	}
	if p.AllowPreview != nil {
		c.eng.qualityMu.Lock()
		c.eng.quality.allowPreview = *p.AllowPreview
		c.eng.qualityMu.Unlock()
	}
	if preloadRelevant {
		c.invalidatePreloadForQueueEdit()
	}
	c.emitState()
	return c.okState(), nil
}

func (c *Controller) stopPlayback() {
	c.generation++
	c.startFlight = false
	c.pausePreload()
	c.p.Stop()
	c.phase = phaseStopped
	c.hasApplied = false
	c.lastErrCode = ""
	c.lastErrMsg = ""
	c.format = nil
	c.emitState()
}

func (c *Controller) stopAndClearQueue() {
	c.generation++
	c.startFlight = false
	c.pausePreloadAndClear()
	c.p.Stop()
	c.queue = nil
	c.index = -1
	c.phase = phaseStopped
	c.hasApplied = false
	c.lastErrCode = ""
	c.lastErrMsg = ""
	c.format = nil
	c.emitQueue()
	c.emitState()
}

// ---- starting tracks and resolving streams ----

func (c *Controller) startTrack(index int, allowLower, allowPreview bool) {
	if index < 0 || index >= len(c.queue) {
		return
	}
	c.index = index
	c.generation++
	gen := c.generation
	c.startFlight = true
	c.pendingAllowLower = allowLower
	c.pendingAllowPreview = allowPreview
	c.pausePreloadAndClear()
	c.p.Stop()
	c.phase = phaseLoading
	c.hasApplied = false
	c.lastErrCode = ""
	c.lastErrMsg = ""
	c.format = nil
	track := c.queue[index]
	cl := c.eng.requireClient()
	if cl == nil {
		c.startFlight = false
		c.phase = phaseErrored
		c.lastErrCode = "not_authenticated"
		c.lastErrMsg = "Log in with Deezer first."
		c.emitState()
		return
	}
	c.emitState()
	go func() {
		plan, err := cl.PrepareStream(track.ID)
		c.resolveCh <- resolveResult{gen: gen, index: index, target: index, plan: plan, err: err, forPreload: false}
	}()
}

func (c *Controller) schedulePreload() {
	if !(c.gapless || c.crossfadeMS > 0) || c.startFlight || !c.hasApplied || len(c.queue) == 0 {
		return
	}
	next, ok := c.expectedNextIndex()
	if !ok {
		return
	}
	if c.preloadReadyIndex == next && c.preloadReadyGen == c.generation {
		return
	}
	// A failed or quality-refused preload is not retried on every state tick;
	// it stays blocked until the track/config changes and pausePreload clears it.
	if c.preloadBlockedIndex == next && c.preloadBlockedGen == c.generation {
		return
	}
	if c.hasPreloadPending && c.preloadPendingIdx == next && c.preloadPendingGen == c.generation {
		return
	}
	cl := c.eng.requireClient()
	if cl == nil {
		return
	}
	gen := c.generation
	track := c.queue[next]
	c.preloadPendingIdx = next
	c.preloadPendingGen = gen
	c.hasPreloadPending = true
	go func() {
		plan, err := cl.PrepareStream(track.ID)
		c.resolveCh <- resolveResult{gen: gen, index: next, target: next, plan: plan, err: err, forPreload: true}
	}()
}

func (c *Controller) onResolved(res resolveResult) {
	if res.forPreload {
		if res.gen != c.generation || !c.hasPreloadPending || c.preloadPendingIdx != res.target {
			return
		}
		c.hasPreloadPending = false
		if res.err != nil || res.plan == nil {
			c.preloadBlockedIndex = res.target
			c.preloadBlockedGen = res.gen
			return
		}
		expected, ok := c.expectedNextIndex()
		if !ok || expected != res.target {
			return
		}
		q := c.eng.qualitySnapshot()
		fi := formatFromPlan(res.plan)
		if reason := c.qualityRejection(fi, q, false, false); reason != "" {
			// The upcoming track is lower quality or a preview: stop preloading
			// it so the natural finish can prompt the user explicitly.
			c.preloadBlockedIndex = res.target
			c.preloadBlockedGen = res.gen
			return
		}
		c.p.Preload(res.plan, c.queue[res.target].DurationMS)
		c.preloadReadyIndex = res.target
		c.preloadReadyGen = res.gen
		return
	}

	if res.gen != c.generation || !c.startFlight || res.index != c.index {
		return
	}
	c.startFlight = false
	if res.err != nil || res.plan == nil {
		pe := c.eng.mapError(res.err)
		c.phase = phaseErrored
		c.hasApplied = false
		c.lastErrCode = pe.Code
		c.lastErrMsg = pe.Message
		c.format = nil
		c.emitState()
		return
	}
	q := c.eng.qualitySnapshot()
	fi := formatFromPlan(res.plan)
	if reason := c.qualityRejection(fi, q, c.pendingAllowLower, c.pendingAllowPreview); reason != "" {
		rpcCode := "quality_unavailable"
		message := "This track is not available at the requested quality."
		if res.plan.Preview {
			message = "Only a 30-second preview is available for this track."
		} else {
			message = "This track is not available in " + qualityDisplayName(q.level) + "."
		}
		c.phase = phaseErrored
		c.hasApplied = false
		c.lastErrCode = rpcCode
		c.lastErrMsg = message
		c.format = &fi
		c.pausePreloadAndClear()
		tooLow := formatTier(fi.RawFormat, fi.Lossless) < requestedTier(q.level)
		c.emit("quality.unavailable", QualityOffer{
			TrackID:        c.queue[c.index].ID,
			Requested:      q.level,
			Resolved:       fi,
			Reason:         reason,
			CanPlayOnce:    !res.plan.Preview && tooLow,
			CanPlayPreview: res.plan.Preview && !q.allowPreview && !c.pendingAllowPreview,
			QueueIndex:     c.index,
		})
		c.emitState()
		return
	}

	if err := c.p.Play(res.plan, c.queue[c.index].DurationMS); err != nil {
		pe := c.eng.mapError(err)
		c.phase = phaseErrored
		c.hasApplied = false
		c.lastErrCode = "playback_error"
		c.lastErrMsg = pe.Message
		c.emitState()
		return
	}
	c.phase = phaseLoading
	c.hasApplied = true
	c.lastErrCode = ""
	c.lastErrMsg = ""
	f := toFormatDTO(c.p.FormatInfo())
	c.format = &f
	c.emitState()
	c.schedulePreload()
}

func qualityDisplayName(level string) string {
	switch level {
	case QualityLossless:
		return "Lossless (HiFi)"
	case QualityHigh:
		return "High (MP3 320)"
	case QualityNormal:
		return "Normal (MP3 128)"
	default:
		return "Best available"
	}
}

func requestedTier(level string) int {
	switch level {
	case QualityLossless:
		return 3
	case QualityHigh:
		return 2
	case QualityNormal:
		return 1
	default:
		return 0
	}
}

// qualityRejection returns "" when the resolved format may play under the
// requested mode, otherwise a stable reason code. "best" is the only mode that
// permits an automatic lower tier; previews still require the separate opt-in.
func (c *Controller) qualityRejection(fi FormatDTO, q qualityConfig, allowLowerOnce, allowPreviewOnce bool) string {
	if fi.Preview && !(q.allowPreview || allowPreviewOnce) {
		return "preview_not_allowed"
	}
	if q.level == QualityBest {
		return ""
	}
	tier := formatTier(fi.RawFormat, fi.Lossless)
	need := requestedTier(q.level)
	if tier >= need {
		return ""
	}
	if fi.Preview && (q.allowPreview || allowPreviewOnce) {
		return ""
	}
	if allowLowerOnce {
		return ""
	}
	return "lower_quality"
}

func formatFromPlan(plan *dz.StreamPlan) FormatDTO {
	raw := plan.Format
	codec, lossless := codecOf(raw)
	return FormatDTO{
		RawFormat: raw, Codec: codec, Lossless: lossless, Preview: plan.Preview,
		OutputRate: 44100, OutputBitDepth: 16, OutputChannels: 2,
	}
}

func codecOf(raw string) (string, bool) {
	u := strings.ToUpper(raw)
	if strings.Contains(u, "FLAC") {
		return "flac", true
	}
	if strings.Contains(u, "MP3") {
		return "mp3", false
	}
	return strings.ToLower(u), false
}

// ---- natural finish / preload ----

func (c *Controller) onFinished() {
	if c.startFlight {
		return
	}
	pst := c.p.State()
	if pst == player.Errored {
		c.phase = phaseErrored
		c.hasApplied = false
		c.lastErrCode = "playback_error"
		c.lastErrMsg = c.p.LastError()
		if c.lastErrMsg == "" {
			c.lastErrMsg = "Playback failed."
		}
		c.pausePreload()
		c.emitState()
		return
	}
	// Gapless/crossfade swap: the player already promoted the preloaded source
	// and is playing it now. Just move the queue index forward and arm the next.
	if c.preloadReadyIndex >= 0 && c.preloadReadyGen == c.generation {
		if expected, ok := c.expectedNextIndex(); ok && expected == c.preloadReadyIndex {
			c.index = c.preloadReadyIndex
			c.preloadReadyIndex = -1
			c.preloadReadyGen = 0
			c.hasPreloadPending = false
			c.preloadPendingIdx = -1
			c.phase = phasePlaying
			c.hasApplied = true
			c.lastErrCode = ""
			c.lastErrMsg = ""
			f := toFormatDTO(c.p.FormatInfo())
			c.format = &f
			c.emitQueue()
			c.emitState()
			c.schedulePreload()
			return
		}
	}
	// No preloaded source was promoted: advance according to repeat mode.
	c.pausePreload()
	if c.repeat == repeatOne {
		c.startTrack(c.index, false, false)
		return
	}
	if next, ok := c.expectedNextIndex(); ok {
		c.startTrack(next, false, false)
		c.emitQueue()
		return
	}
	c.phase = phaseStopped
	c.hasApplied = false
	c.emitState()
}

func (c *Controller) pausePreload() {
	c.p.ClearPreload()
	c.preloadReadyIndex = -1
	c.preloadReadyGen = 0
	c.hasPreloadPending = false
	c.preloadPendingIdx = -1
	c.preloadPendingGen = 0
	c.preloadBlockedIndex = -1
	c.preloadBlockedGen = 0
}

func (c *Controller) pausePreloadAndClear() {
	c.pausePreload()
}

// invalidatePreloadForQueueEdit clears a stale preload and re-arms it when
// playback is still active. Called for queue/shuffle/repeat/settings edits.
func (c *Controller) invalidatePreloadForQueueEdit() {
	if !c.hasApplied || c.startFlight {
		c.pausePreload()
		return
	}
	c.pausePreload()
	c.schedulePreload()
}

// ---- ticks ----

func (c *Controller) onStateTick() {
	// Follow real player transitions (Loading -> Playing, Paused, Errored).
	if c.hasApplied && !c.startFlight {
		switch c.p.State() {
		case player.Loading:
			if c.phase != phasePaused {
				c.phase = phaseLoading
			}
		case player.Playing:
			c.phase = phasePlaying
		case player.Paused:
			c.phase = phasePaused
		case player.Errored:
			if c.phase != phaseErrored {
				c.phase = phaseErrored
				c.hasApplied = false
				c.lastErrCode = "playback_error"
				c.lastErrMsg = c.p.LastError()
				if c.lastErrMsg == "" {
					c.lastErrMsg = "Playback failed."
				}
				c.pausePreload()
			}
		}
		if c.hasApplied {
			f := toFormatDTO(c.p.FormatInfo())
			if f.RawFormat != "" {
				c.format = &f
			}
			// If the preload was scheduled but the actor missed the call, arm it
			// again while the track is near its end.
			c.schedulePreload()
		}
	}
	c.emitState()
}

func (c *Controller) onSpectrumTick() {
	if !c.spectrumEnabled {
		return
	}
	st := c.p.State()
	if c.hasApplied && (st == player.Playing || st == player.Loading) {
		c.spectrumIdleSent = false
		var bins []float64
		for {
			n := c.p.ReadPCMTap(c.tapBuf)
			if n <= 0 {
				break
			}
			if got := c.analyzer.Push(c.tapBuf[:n]); got != nil {
				bins = got
			}
		}
		if bins == nil {
			bins = c.analyzer.Bands()
		}
		c.emitSpectrum(bins)
		return
	}
	// While idle, emit frames only until the bars have decayed to zero, then
	// stay quiet instead of sending 30 zero-filled frames per second.
	bins := c.analyzer.Silence()
	allZero := true
	for _, v := range bins {
		if v != 0 {
			allZero = false
			break
		}
	}
	if allZero && c.spectrumIdleSent {
		return
	}
	c.spectrumIdleSent = allZero
	c.emitSpectrum(bins)
}

// ---- equalizer ----

func (c *Controller) eqDTO() EQDTO {
	return EQDTO{
		Enabled:     c.p.EQEnabled(),
		Preset:      c.p.EQPreset(),
		PresetNames: player.EQPresetNames(),
		Bands:       c.p.EQBands(),
		Gains:       c.p.EQGains(),
		PreampDB:    c.p.EQPreampDB(),
	}
}

func (c *Controller) cmdEQSet(raw []byte) (any, *protocol.Error) {
	var p struct {
		Enabled *bool      `json:"enabled"`
		Preset  *string    `json:"preset"`
		Gains   *[]float64 `json:"gains"`
		Preamp  *float64   `json:"preampDb"`
	}
	if pe := protocol.DecodeParams(raw, &p); pe != nil {
		return nil, pe
	}
	if p.Preset != nil && *p.Preset != "" && *p.Preset != "custom" {
		if err := c.p.SetEQPreset(*p.Preset); err != nil {
			return nil, protocol.NewError("invalid_params", "Unknown equalizer preset.", false)
		}
	}
	if p.Gains != nil {
		if len(*p.Gains) != len(c.p.EQBands()) {
			return nil, protocol.NewError("invalid_params", "Expected one gain per equalizer band.", false)
		}
		if err := c.p.SetEQGains(*p.Gains); err != nil {
			return nil, protocol.NewError("invalid_params", "Could not apply equalizer gains.", false)
		}
	}
	if p.Preamp != nil {
		c.p.SetEQPreamp(*p.Preamp)
	}
	if p.Enabled != nil {
		c.p.SetEQEnabled(*p.Enabled)
	}
	return c.eqDTO(), nil
}

func sanitizeTrack(t TrackDTO) (TrackDTO, *protocol.Error) {
	id := strings.TrimSpace(t.ID)
	if id == "" || len(id) > 128 {
		return t, protocol.NewError("invalid_params", "Track id is missing or invalid.", false)
	}
	trim := func(s string, max int) string {
		s = strings.TrimSpace(s)
		if len(s) > max {
			s = s[:max]
		}
		return s
	}
	out := TrackDTO{
		ID:         id,
		Title:      trim(t.Title, 512),
		Artist:     trim(t.Artist, 512),
		Album:      trim(t.Album, 512),
		ArtworkURL: trim(t.ArtworkURL, 2048),
		DurationMS: t.DurationMS,
		Explicit:   t.Explicit,
		Year:       trim(t.Year, 16),
	}
	if out.Title == "" {
		out.Title = "Unknown track"
	}
	if out.ArtworkURL != "" && !strings.HasPrefix(out.ArtworkURL, "https://") {
		out.ArtworkURL = ""
	}
	if len(t.Artists) > 0 && len(t.Artists) <= 16 {
		for _, a := range t.Artists {
			out.Artists = append(out.Artists, ArtistDTO{ID: trim(a.ID, 128), Name: trim(a.Name, 256)})
		}
	}
	if out.DurationMS < 0 {
		out.DurationMS = 0
	}
	return out, nil
}
