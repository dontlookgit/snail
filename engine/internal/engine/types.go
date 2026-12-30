package engine

import (
	"strings"

	dz "github.com/Cycl0o0/OpenDeezer/v4/sdk/deezer"
	"github.com/Cycl0o0/OpenDeezer/v4/sdk/player"
)

// ArtistDTO is a track credit.
type ArtistDTO struct {
	ID   string `json:"id"`
	Name string `json:"name"`
}

// TrackDTO is the protocol representation of a Deezer track. It intentionally
// contains no stream URLs or decryption material.
type TrackDTO struct {
	ID          string      `json:"id"`
	Title       string      `json:"title"`
	Artist      string      `json:"artist"`
	Artists     []ArtistDTO `json:"artists,omitempty"`
	Album       string      `json:"album,omitempty"`
	ArtworkURL  string      `json:"artworkUrl,omitempty"`
	DurationMS  int64       `json:"durationMs"`
	Explicit    bool        `json:"explicit,omitempty"`
	TrackNumber int         `json:"trackNumber,omitempty"`
	Year        string      `json:"year,omitempty"`
}

// AlbumDTO is a search/browse album.
type AlbumDTO struct {
	ID         string `json:"id"`
	Name       string `json:"name"`
	Artist     string `json:"artist"`
	ArtworkURL string `json:"artworkUrl,omitempty"`
}

// ArtistInfoDTO is a search/browse artist.
type ArtistInfoDTO struct {
	ID         string `json:"id"`
	Name       string `json:"name"`
	ArtworkURL string `json:"artworkUrl,omitempty"`
	Fans       int    `json:"fans,omitempty"`
}

// PlaylistDTO is a user playlist.
type PlaylistDTO struct {
	ID         string `json:"id"`
	Name       string `json:"name"`
	Owner      string `json:"owner,omitempty"`
	TrackCount int    `json:"trackCount"`
	ArtworkURL string `json:"artworkUrl,omitempty"`
}

// SearchDTO groups search results.
type SearchDTO struct {
	Tracks    []TrackDTO      `json:"tracks"`
	Albums    []AlbumDTO      `json:"albums"`
	Artists   []ArtistInfoDTO `json:"artists"`
	Playlists []PlaylistDTO   `json:"playlists"`
}

// AccountDTO is safe to display: the numeric Deezer user id is deliberately
// omitted from protocol messages.
type AccountDTO struct {
	Name     string `json:"name"`
	Offer    string `json:"offer"`
	CanHQ    bool   `json:"canHq"`
	CanHiFi  bool   `json:"canHifi"`
	Premium  bool   `json:"premium"`
	LoggedIn bool   `json:"loggedIn"`
}

// LoginResult is returned by auth.login and auth.status.
type LoginResult struct {
	LoggedIn bool        `json:"loggedIn"`
	Account  *AccountDTO `json:"account,omitempty"`
}

// FormatDTO reports the resolved source stream and the active output format.
type FormatDTO struct {
	RawFormat      string `json:"rawFormat"`
	Codec          string `json:"codec"`
	Lossless       bool   `json:"lossless"`
	SampleRate     int    `json:"sampleRate"`
	BitDepth       int    `json:"bitDepth"`
	Channels       int    `json:"channels"`
	BitrateKbps    int    `json:"bitrateKbps"`
	Preview        bool   `json:"preview"`
	OutputRate     int    `json:"outputRate"`
	OutputBitDepth int    `json:"outputBitDepth"`
	OutputChannels int    `json:"outputChannels"`
}

// QualityOffer explains why a resolved stream was refused. The frontend uses it
// to ask for explicit consent before playing anything below the requested tier.
type QualityOffer struct {
	TrackID        string    `json:"trackId"`
	Requested      string    `json:"requested"`
	Resolved       FormatDTO `json:"resolved"`
	Reason         string    `json:"reason"`
	CanPlayOnce    bool      `json:"canPlayOnce"`
	CanPlayPreview bool      `json:"canPlayPreview"`
	QueueIndex     int       `json:"queueIndex"`
}

// PlaybackStateDTO is pushed as player.state at ~5 Hz and on every change.
type PlaybackStateDTO struct {
	State            string     `json:"state"`
	PositionMS       int64      `json:"positionMs"`
	DurationMS       int64      `json:"durationMs"`
	Track            *TrackDTO  `json:"track,omitempty"`
	Index            int        `json:"index"`
	QueueLength      int        `json:"queueLength"`
	HasNext          bool       `json:"hasNext"`
	HasPrevious      bool       `json:"hasPrevious"`
	Shuffle          bool       `json:"shuffle"`
	Repeat           string     `json:"repeat"`
	Volume           float64    `json:"volume"`
	Format           *FormatDTO `json:"format,omitempty"`
	QualityRequested string     `json:"qualityRequested"`
	Error            string     `json:"error,omitempty"`
	ErrorCode        string     `json:"errorCode,omitempty"`
	Gapless          bool       `json:"gapless"`
	ReplayGain       bool       `json:"replayGain"`
	CrossfadeMS      int        `json:"crossfadeMs"`
	SpectrumEnabled  bool       `json:"spectrumEnabled"`
	OutputDeviceID   string     `json:"outputDeviceId"`
}

// QueueDTO is the effective playback order. Index is the current entry.
type QueueDTO struct {
	Queue []TrackDTO `json:"queue"`
	Index int        `json:"index"`
}

// SnapshotDTO is returned by playback.snapshot.
type SnapshotDTO struct {
	State PlaybackStateDTO `json:"state"`
	Queue []TrackDTO       `json:"queue"`
	Index int              `json:"index"`
}

// DeviceDTO is an audio output device.
type DeviceDTO struct {
	ID        string `json:"id"`
	Name      string `json:"name"`
	IsDefault bool   `json:"isDefault"`
}

// EQDTO describes the current equalizer, including the fixed band centers.
type EQDTO struct {
	Enabled     bool      `json:"enabled"`
	Preset      string    `json:"preset"`
	PresetNames []string  `json:"presetNames"`
	Bands       []float64 `json:"bands"`
	Gains       []float64 `json:"gains"`
	PreampDB    float64   `json:"preampDb"`
}

// LyricsDTO is plain and optional time-synced lyrics.
type LyricsDTO struct {
	Plain  string         `json:"plain"`
	Synced []LyricLineDTO `json:"synced,omitempty"`
}

// LyricLineDTO is one timed lyric line.
type LyricLineDTO struct {
	TimeMS int64  `json:"timeMs"`
	Text   string `json:"text"`
}

// HelloResult is returned by engine.hello.
type HelloResult struct {
	Engine          string `json:"engine"`
	Version         string `json:"version"`
	Protocol        int    `json:"protocol"`
	ExclusiveOutput bool   `json:"exclusiveOutput"`
	BitPerfect      bool   `json:"bitPerfect"`
	ParametricEQ    bool   `json:"parametricEq"`
	SpectrumTap     bool   `json:"spectrumTap"`
}

func toArtistDTOs(artists []dz.Artist) []ArtistDTO {
	out := make([]ArtistDTO, 0, len(artists))
	for _, a := range artists {
		out = append(out, ArtistDTO{ID: a.ID, Name: a.Name})
	}
	return out
}

func joinArtists(artists []dz.Artist) string {
	names := make([]string, 0, len(artists))
	for _, a := range artists {
		if a.Name != "" {
			names = append(names, a.Name)
		}
	}
	return strings.Join(names, ", ")
}

func toTrackDTO(t dz.Track) TrackDTO {
	return TrackDTO{
		ID:          t.ID,
		Title:       t.Name,
		Artist:      joinArtists(t.Artists),
		Artists:     toArtistDTOs(t.Artists),
		Album:       t.AlbumName,
		ArtworkURL:  t.ArtworkURL,
		DurationMS:  t.DurationMS,
		Explicit:    t.Explicit,
		TrackNumber: t.TrackNumber,
		Year:        t.Year,
	}
}

func toTrackDTOs(ts []dz.Track) []TrackDTO {
	out := make([]TrackDTO, 0, len(ts))
	for _, t := range ts {
		out = append(out, toTrackDTO(t))
	}
	return out
}

func toPlaylistDTOs(ps []dz.Playlist) []PlaylistDTO {
	out := make([]PlaylistDTO, 0, len(ps))
	for _, p := range ps {
		out = append(out, PlaylistDTO{
			ID: p.ID, Name: p.Name, Owner: p.Owner, TrackCount: p.TrackCount, ArtworkURL: p.ArtworkURL,
		})
	}
	return out
}

func toAlbumDTOs(as []dz.Album) []AlbumDTO {
	out := make([]AlbumDTO, 0, len(as))
	for _, a := range as {
		out = append(out, AlbumDTO{
			ID: a.ID, Name: a.Name, Artist: joinArtists(a.Artists), ArtworkURL: a.ArtworkURL,
		})
	}
	return out
}

func toArtistInfoDTOs(as []dz.ArtistInfo) []ArtistInfoDTO {
	out := make([]ArtistInfoDTO, 0, len(as))
	for _, a := range as {
		out = append(out, ArtistInfoDTO{ID: a.ID, Name: a.Name, ArtworkURL: a.ArtworkURL, Fans: a.NbFans})
	}
	return out
}

func toAccountDTO(a dz.Account) AccountDTO {
	return AccountDTO{
		Name: a.Name, Offer: a.Offer, CanHQ: a.CanHQ, CanHiFi: a.CanHiFi, Premium: a.Premium, LoggedIn: a.LoggedIn,
	}
}

func toFormatDTO(fi player.FormatInfo) FormatDTO {
	return FormatDTO{
		RawFormat:      fi.RawFormat,
		Codec:          fi.Codec,
		Lossless:       fi.Lossless,
		SampleRate:     fi.SampleRate,
		BitDepth:       fi.BitDepth,
		Channels:       fi.Channels,
		BitrateKbps:    fi.BitrateKbps,
		Preview:        fi.Preview,
		OutputRate:     fi.OutputRate,
		OutputBitDepth: fi.OutputBitDepth,
		OutputChannels: fi.OutputChannels,
	}
}

func formatTier(raw string, lossless bool) int {
	if lossless {
		return 3
	}
	u := strings.ToUpper(raw)
	switch {
	case strings.Contains(u, "MP3_320"):
		return 2
	case strings.Contains(u, "MP3_256"):
		return 2
	case strings.Contains(u, "MP3_128"):
		return 1
	case strings.Contains(u, "MP3_64"):
		return 1
	default:
		return 1
	}
}
