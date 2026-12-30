package engine

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"strings"
	"sync"
	"time"

	dz "github.com/Cycl0o0/OpenDeezer/v4/sdk/deezer"
	"github.com/Cycl0o0/OpenDeezer/v4/sdk/player"

	"snail/engine/internal/protocol"
)

const Version = "0.1.0"

// Quality levels. "lossless" is the strict default; "best" is the only mode
// that accepts an automatic lower-quality stream.
const (
	QualityLossless = "lossless"
	QualityHigh     = "high"
	QualityNormal   = "normal"
	QualityBest     = "best"
)

type qualityConfig struct {
	level        string
	allowPreview bool
}

// Engine owns the Deezer session and the playback controller.
type Engine struct {
	emit func(event string, data any)

	authMu  sync.RWMutex
	client  *dz.Client
	account *AccountDTO

	qualityMu sync.RWMutex
	quality   qualityConfig

	playback *Controller

	browseSem chan struct{}
	logger    *log.Logger
}

// New creates an engine, including the audio output device.
func New(emit func(string, any), logger *log.Logger) (*Engine, error) {
	if emit == nil {
		emit = func(string, any) {}
	}
	if logger == nil {
		logger = log.New(io.Discard, "", 0)
	}
	p, err := player.NewPlayer()
	if err != nil {
		return nil, fmt.Errorf("audio output unavailable: %w", err)
	}
	e := &Engine{
		emit:      emit,
		quality:   qualityConfig{level: QualityLossless, allowPreview: false},
		browseSem: make(chan struct{}, 6),
		logger:    logger,
	}
	e.playback = newController(e, p)
	return e, nil
}

// Close stops playback and releases the audio device.
func (e *Engine) Close() {
	if e.playback != nil {
		e.playback.Close()
	}
}

// ---- auth / quality accessors used by the controller and handlers ----

func (e *Engine) clientSnapshot() *dz.Client {
	e.authMu.RLock()
	defer e.authMu.RUnlock()
	return e.client
}

func (e *Engine) qualitySnapshot() qualityConfig {
	e.qualityMu.RLock()
	defer e.qualityMu.RUnlock()
	return e.quality
}

func (e *Engine) accountSnapshot() *AccountDTO {
	e.authMu.RLock()
	defer e.authMu.RUnlock()
	if e.account == nil {
		return nil
	}
	c := *e.account
	return &c
}

func sdkQualityFor(level string) int {
	switch level {
	case QualityHigh:
		return dz.QualityHigh
	case QualityNormal:
		return dz.QualityNormal
	default: // lossless, best
		return dz.QualityLossless
	}
}

func validQuality(level string) bool {
	switch level {
	case QualityLossless, QualityHigh, QualityNormal, QualityBest:
		return true
	default:
		return false
	}
}

// Handle executes one request and returns its response envelope. It never
// returns authentication tokens in errors.
func (e *Engine) Handle(ctx context.Context, req protocol.Request) protocol.Response {
	resp := protocol.Response{ID: req.ID}
	result, rpcErr := e.dispatch(ctx, req)
	if rpcErr != nil {
		resp.Error = rpcErr
		return resp
	}
	resp.Result = result
	return resp
}

func (e *Engine) dispatch(ctx context.Context, req protocol.Request) (any, *protocol.Error) {
	switch req.Method {
	case "engine.hello":
		return HelloResult{
			Engine: "snail-engine", Version: Version, Protocol: protocol.ProtocolVersion,
			ExclusiveOutput: false, BitPerfect: false, ParametricEQ: false, SpectrumTap: true,
		}, nil
	case "auth.login":
		return e.handleLogin(req)
	case "auth.logout":
		e.handleLogout()
		return map[string]bool{"ok": true}, nil
	case "auth.status":
		acc := e.accountSnapshot()
		return LoginResult{LoggedIn: acc != nil, Account: acc}, nil
	case "quality.set":
		return e.handleQualitySet(req)
	case "library.favorites":
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		ts, err := cl.Favorites()
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]any{"tracks": toTrackDTOs(ts)}, nil
	case "library.playlists":
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		ps, err := cl.Playlists()
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]any{"playlists": toPlaylistDTOs(ps)}, nil
	case "library.addFavorite", "library.removeFavorite":
		var p struct {
			TrackID string `json:"trackId"`
		}
		if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
			return nil, pe
		}
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		if strings.TrimSpace(p.TrackID) == "" {
			return nil, protocol.NewError("invalid_params", "Track id is required.", false)
		}
		var err error
		if req.Method == "library.addFavorite" {
			err = cl.AddFavoriteTrack(p.TrackID)
		} else {
			err = cl.RemoveFavoriteTrack(p.TrackID)
		}
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]bool{"ok": true}, nil
	case "artist.top":
		var p struct {
			ID string `json:"id"`
		}
		if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
			return nil, pe
		}
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		ts, err := cl.ArtistTop(p.ID)
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]any{"tracks": toTrackDTOs(ts)}, nil
	case "library.playlistTracks":
		var p struct {
			ID string `json:"id"`
		}
		if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
			return nil, pe
		}
		if strings.TrimSpace(p.ID) == "" {
			return nil, protocol.NewError("invalid_params", "Playlist id is required.", false)
		}
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		ts, err := cl.PlaylistTracks(p.ID)
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]any{"tracks": toTrackDTOs(ts)}, nil
	case "album.tracks":
		var p struct {
			ID string `json:"id"`
		}
		if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
			return nil, pe
		}
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		ts, err := cl.AlbumTracks(p.ID)
		if err != nil {
			return nil, e.mapError(err)
		}
		return map[string]any{"tracks": toTrackDTOs(ts)}, nil
	case "catalog.search":
		return e.handleSearch(ctx, req)
	case "lyrics.get":
		var p struct {
			TrackID string `json:"trackId"`
		}
		if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
			return nil, pe
		}
		cl := e.requireClient()
		if cl == nil {
			return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
		}
		l, err := cl.Lyrics(p.TrackID)
		if err != nil {
			return nil, e.mapError(err)
		}
		out := LyricsDTO{Plain: l.Plain}
		for _, line := range l.Synced {
			out.Synced = append(out.Synced, LyricLineDTO{TimeMS: line.TimeMS, Text: line.Text})
		}
		return out, nil
	}

	if strings.HasPrefix(req.Method, "player.") || strings.HasPrefix(req.Method, "queue.") ||
		strings.HasPrefix(req.Method, "settings.") || strings.HasPrefix(req.Method, "spectrum.") ||
		strings.HasPrefix(req.Method, "audio.") || req.Method == "eq.get" || req.Method == "eq.set" ||
		req.Method == "playback.snapshot" {
		return e.playback.Handle(ctx, req)
	}

	return nil, protocol.NewError("unknown_method", "Unknown engine method: "+req.Method, false)
}

func (e *Engine) requireClient() *dz.Client {
	return e.clientSnapshot()
}

func (e *Engine) handleLogin(req protocol.Request) (any, *protocol.Error) {
	var p struct {
		ARL string `json:"arl"`
	}
	if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
		return nil, pe
	}
	arl := strings.TrimSpace(p.ARL)
	if len(arl) == 0 || len(arl) > 4096 {
		return nil, protocol.NewError("invalid_credentials", "Paste a valid Deezer ARL cookie.", false)
	}
	cl := dz.New(arl)
	q := e.qualitySnapshot()
	cl.SetQuality(sdkQualityFor(q.level))
	if err := cl.Login(); err != nil {
		return nil, e.mapError(err)
	}
	acc := cl.Account()
	dto := toAccountDTO(acc)

	// A different account starts from a clean transport state.
	e.playback.ResetForAccountChange()
	e.authMu.Lock()
	e.client = cl
	e.account = &dto
	e.authMu.Unlock()
	e.emit("auth.changed", LoginResult{LoggedIn: true, Account: &dto})
	e.playback.PublishAll()
	e.logger.Printf("auth: login succeeded (offer=%s hifi=%v)", dto.Offer, dto.CanHiFi)
	return LoginResult{LoggedIn: true, Account: &dto}, nil
}

func (e *Engine) handleLogout() {
	e.playback.ResetForAccountChange()
	e.authMu.Lock()
	e.client = nil
	e.account = nil
	e.authMu.Unlock()
	e.emit("auth.changed", LoginResult{LoggedIn: false})
	e.playback.PublishAll()
	e.logger.Printf("auth: logged out")
}

func (e *Engine) handleQualitySet(req protocol.Request) (any, *protocol.Error) {
	var p struct {
		Level        *string `json:"level"`
		AllowPreview *bool   `json:"allowPreview"`
	}
	if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
		return nil, pe
	}
	e.qualityMu.Lock()
	if p.Level != nil {
		if !validQuality(*p.Level) {
			e.qualityMu.Unlock()
			return nil, protocol.NewError("invalid_params", "Unknown quality level.", false)
		}
		e.quality.level = *p.Level
	}
	if p.AllowPreview != nil {
		e.quality.allowPreview = *p.AllowPreview
	}
	q := e.quality
	e.qualityMu.Unlock()
	if cl := e.clientSnapshot(); cl != nil {
		cl.SetQuality(sdkQualityFor(q.level))
	}
	e.playback.PublishState()
	return map[string]any{"level": q.level, "allowPreview": q.allowPreview}, nil
}

func (e *Engine) handleSearch(ctx context.Context, req protocol.Request) (any, *protocol.Error) {
	var p struct {
		Query string `json:"query"`
	}
	if pe := protocol.DecodeParams(req.Params, &p); pe != nil {
		return nil, pe
	}
	q := strings.TrimSpace(p.Query)
	if q == "" {
		return SearchDTO{Tracks: []TrackDTO{}, Albums: []AlbumDTO{}, Artists: []ArtistInfoDTO{}, Playlists: []PlaylistDTO{}}, nil
	}
	if len(q) > 256 {
		q = q[:256]
	}
	cl := e.requireClient()
	if cl == nil {
		return nil, protocol.NewError("not_authenticated", "Log in with Deezer first.", false)
	}
	select {
	case e.browseSem <- struct{}{}:
		defer func() { <-e.browseSem }()
	case <-ctx.Done():
		return nil, protocol.NewError("cancelled", "The request was cancelled.", false)
	}
	res, err := cl.Search(q)
	if err != nil {
		return nil, e.mapError(err)
	}
	return SearchDTO{
		Tracks:    toTrackDTOs(res.Tracks),
		Albums:    toAlbumDTOs(res.Albums),
		Artists:   toArtistInfoDTOs(res.Artists),
		Playlists: toPlaylistDTOs(res.Playlists),
	}, nil
}

func (e *Engine) mapError(err error) *protocol.Error {
	if err == nil {
		return nil
	}
	switch {
	case errors.Is(err, dz.ErrARLExpired):
		e.emit("auth.changed", LoginResult{LoggedIn: false})
		return protocol.NewError("auth_expired", "Your Deezer session has expired. Log in again.", false)
	case errors.Is(err, dz.ErrNoNetwork):
		return protocol.NewError("network_error", "Could not reach Deezer. Check your internet connection.", true)
	case errors.Is(err, context.Canceled), errors.Is(err, context.DeadlineExceeded):
		return protocol.NewError("cancelled", "The request was cancelled.", false)
	default:
		msg := err.Error()
		msg = redactURLs(msg)
		if len(msg) > 300 {
			msg = msg[:300]
		}
		return protocol.NewError("deezer_error", msg, false)
	}
}

// redactURLs removes URL-shaped text so signed media links can never leak into
// logs or UI errors.
func redactURLs(s string) string {
	for _, prefix := range []string{"http://", "https://"} {
		for {
			i := strings.Index(s, prefix)
			if i < 0 {
				break
			}
			j := i + len(prefix)
			for j < len(s) && s[j] != ' ' && s[j] != '"' && s[j] != '\'' && s[j] != '\n' && s[j] != ')' {
				j++
			}
			s = s[:i] + "[redacted-url]" + s[j:]
		}
	}
	return s
}

// ---- stdio server ----

// Server reads newline-delimited requests from r, dispatches them, and writes
// responses/events to w. No network listener is ever opened.
type Server struct {
	eng    *Engine
	writeM sync.Mutex
	w      *bufio.Writer
	enc    *json.Encoder
	logger *log.Logger
}

// NewServer wires an engine to an output stream. The caller supplies the input
// reader to Serve; no network listener is involved.
func NewServer(w io.Writer, logger *log.Logger) (*Server, error) {
	if logger == nil {
		logger = log.New(io.Discard, "", 0)
	}
	s := &Server{w: bufio.NewWriter(w), logger: logger}
	s.enc = json.NewEncoder(s.w)
	eng, err := New(func(event string, data any) {
		s.write(protocol.Event{Event: event, Data: data})
	}, logger)
	if err != nil {
		return nil, err
	}
	s.eng = eng
	return s, nil
}

func (s *Server) write(v any) {
	s.writeM.Lock()
	defer s.writeM.Unlock()
	if err := s.enc.Encode(v); err != nil {
		s.logger.Printf("protocol write failed: %v", err)
		return
	}
	// Flush after every frame so the frontend sees events immediately.
	if err := s.w.Flush(); err != nil {
		s.logger.Printf("protocol flush failed: %v", err)
	}
}

// Serve processes requests until EOF. Every request gets its own goroutine so a
// slow browse call never blocks transport commands.
func (s *Server) Serve(r io.Reader) {
	defer s.eng.Close()
	reader := bufio.NewReaderSize(r, 64*1024)
	var wg sync.WaitGroup
	for {
		line, err := readLimitedLine(reader, protocol.MaxFrameBytes)
		if err != nil {
			if !errors.Is(err, io.EOF) {
				s.write(protocol.Event{Event: "engine.fatal", Data: map[string]string{"message": err.Error()}})
			}
			break
		}
		if len(strings.TrimSpace(string(line))) == 0 {
			continue
		}
		var req protocol.Request
		if jerr := json.Unmarshal(line, &req); jerr != nil || req.Method == "" || req.ID == 0 {
			s.write(protocol.Response{ID: req.ID, Error: protocol.NewError("invalid_request", "Malformed protocol request.", false)})
			continue
		}
		wg.Add(1)
		go func(req protocol.Request) {
			defer wg.Done()
			ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
			defer cancel()
			resp := s.eng.Handle(ctx, req)
			s.write(resp)
		}(req)
	}
	wg.Wait()
}

func readLimitedLine(r *bufio.Reader, limit int) ([]byte, error) {
	var line []byte
	for {
		chunk, isPrefix, err := r.ReadLine()
		if err != nil {
			if len(line) > 0 {
				return line, nil
			}
			return nil, err
		}
		if len(line)+len(chunk) > limit {
			return nil, &protocol.FrameTooLargeError{Limit: limit}
		}
		line = append(line, chunk...)
		if !isPrefix {
			return line, nil
		}
	}
}
