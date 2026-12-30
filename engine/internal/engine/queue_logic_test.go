package engine

import (
	"strings"
	"testing"

	"snail/engine/internal/protocol"
)

func TestNextIndexFollowsRepeatMode(t *testing.T) {
	c := &Controller{queue: []TrackDTO{{ID: "a"}, {ID: "b"}, {ID: "c"}}, index: 1, repeat: repeatOff}
	if next, ok := c.expectedNextIndex(); !ok || next != 2 {
		t.Fatalf("repeat off middle: got (%d,%v)", next, ok)
	}
	c.index = 2
	if _, ok := c.expectedNextIndex(); ok {
		t.Fatal("repeat off at end should have no next")
	}
	c.repeat = repeatAll
	if next, ok := c.expectedNextIndex(); !ok || next != 0 {
		t.Fatalf("repeat all should wrap: got (%d,%v)", next, ok)
	}
	c.repeat = repeatOne
	if _, ok := c.expectedNextIndex(); ok {
		t.Fatal("repeat one must not preload a different track")
	}
}

func TestPreviousIndexAndWrapping(t *testing.T) {
	c := &Controller{queue: []TrackDTO{{ID: "a"}, {ID: "b"}}, index: 1, repeat: repeatOff}
	if prev, ok := c.prevIndex(); !ok || prev != 0 {
		t.Fatalf("got (%d,%v)", prev, ok)
	}
	c.index = 0
	if _, ok := c.prevIndex(); ok {
		t.Fatal("start with repeat off should not wrap")
	}
	c.repeat = repeatAll
	if prev, ok := c.prevIndex(); !ok || prev != 1 {
		t.Fatalf("repeat all should wrap backwards: got (%d,%v)", prev, ok)
	}
}

func TestSanitizeTrackRejectsMissingIDAndUnsafeArtwork(t *testing.T) {
	if _, err := sanitizeTrack(TrackDTO{Title: "x"}); err == nil {
		t.Fatal("expected missing id rejection")
	}
	got, err := sanitizeTrack(TrackDTO{ID: "1", Title: "  Song  ", ArtworkURL: "http://insecure.example/a.jpg", DurationMS: -5})
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}
	if got.ArtworkURL != "" {
		t.Fatalf("non-https artwork URL survived: %q", got.ArtworkURL)
	}
	if got.DurationMS != 0 || got.Title != "Song" {
		t.Fatalf("unexpected sanitized track: %+v", got)
	}
}

func TestRedactURLsRemovesSignedLinks(t *testing.T) {
	in := "GET https://cdna.dzcdn.net/media/abc?sig=SECRET failed"
	got := redactURLs(in)
	if strings.Contains(got, "SECRET") || strings.Contains(got, "https://") {
		t.Fatalf("URL was not redacted: %q", got)
	}
}

func TestParseErrorIsStable(t *testing.T) {
	_, err := sanitizeTrack(TrackDTO{ID: strings.Repeat("a", 200)})
	if err == nil || err.Code != "invalid_params" {
		t.Fatalf("expected invalid_params, got %+v", err)
	}
	_ = protocol.ProtocolVersion
}
