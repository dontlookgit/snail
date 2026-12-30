package engine

import "testing"

func fi(raw string) FormatDTO {
	codec, lossless := codecOf(raw)
	return FormatDTO{RawFormat: raw, Codec: codec, Lossless: lossless}
}

func TestQualityRejectionIsStrictByDefault(t *testing.T) {
	c := &Controller{}
	cases := []struct {
		name         string
		format       FormatDTO
		q            qualityConfig
		allowLower   bool
		allowPreview bool
		want         string
	}{
		{"lossless accepts flac", fi("FLAC"), qualityConfig{level: QualityLossless}, false, false, ""},
		{"lossless rejects mp3 320", fi("MP3_320"), qualityConfig{level: QualityLossless}, false, false, "lower_quality"},
		{"explicit once allows mp3 320", fi("MP3_320"), qualityConfig{level: QualityLossless}, true, false, ""},
		{"high accepts mp3 320", fi("MP3_320"), qualityConfig{level: QualityHigh}, false, false, ""},
		{"high accepts flac as higher tier", fi("FLAC"), qualityConfig{level: QualityHigh}, false, false, ""},
		{"high rejects mp3 128", fi("MP3_128"), qualityConfig{level: QualityHigh}, false, false, "lower_quality"},
		{"normal accepts mp3 128", fi("MP3_128"), qualityConfig{level: QualityNormal}, false, false, ""},
		{"best accepts lower automatically", fi("MP3_128"), qualityConfig{level: QualityBest}, false, false, ""},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			if got := c.qualityRejection(tc.format, tc.q, tc.allowLower, tc.allowPreview); got != tc.want {
				t.Fatalf("got %q, want %q", got, tc.want)
			}
		})
	}
}

func TestPreviewRequiresExplicitConsentEvenInBestMode(t *testing.T) {
	c := &Controller{}
	preview := fi("MP3_128")
	preview.Preview = true
	if got := c.qualityRejection(preview, qualityConfig{level: QualityBest}, false, false); got != "preview_not_allowed" {
		t.Fatalf("best mode preview without opt-in: got %q", got)
	}
	if got := c.qualityRejection(preview, qualityConfig{level: QualityLossless, allowPreview: true}, false, false); got != "" {
		t.Fatalf("preview with global opt-in should play, got %q", got)
	}
	if got := c.qualityRejection(preview, qualityConfig{level: QualityLossless}, false, true); got != "" {
		t.Fatalf("preview with one-play consent should play, got %q", got)
	}
}

func TestRequestedTierOrdering(t *testing.T) {
	if !(requestedTier(QualityLossless) > requestedTier(QualityHigh) &&
		requestedTier(QualityHigh) > requestedTier(QualityNormal)) {
		t.Fatal("quality tiers are not ordered")
	}
	if formatTier("FLAC", true) <= formatTier("MP3_320", false) {
		t.Fatal("FLAC must rank above MP3 320")
	}
}
