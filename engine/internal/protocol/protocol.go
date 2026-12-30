// Package protocol defines the newline-delimited JSON messages exchanged with
// the Qt frontend over stdin/stdout. Only the engine writes protocol frames to
// stdout; diagnostics belong on stderr.
package protocol

import (
	"encoding/json"
	"errors"
	"fmt"
)

// ProtocolVersion is bumped on incompatible wire changes.
const ProtocolVersion = 1

// MaxFrameBytes bounds one incoming request line.
const MaxFrameBytes = 4 << 20

// Request is one frontend invocation. Responses echo ID.
type Request struct {
	ID     uint64          `json:"id"`
	Method string          `json:"method"`
	Params json.RawMessage `json:"params,omitempty"`
}

// Response is a reply to exactly one Request.
type Response struct {
	ID     uint64 `json:"id"`
	Result any    `json:"result,omitempty"`
	Error  *Error `json:"error,omitempty"`
}

// Event is an unsolicited engine notification.
type Event struct {
	Event string `json:"event"`
	Data  any    `json:"data,omitempty"`
}

// Error is a stable, UI-mappable failure. Messages must never contain secrets.
type Error struct {
	Code      string         `json:"code"`
	Message   string         `json:"message"`
	Retryable bool           `json:"retryable,omitempty"`
	Details   map[string]any `json:"details,omitempty"`
}

func (e *Error) Error() string { return e.Code + ": " + e.Message }

// NewError builds a protocol error.
func NewError(code, message string, retryable bool) *Error {
	return &Error{Code: code, Message: message, Retryable: retryable}
}

// WithDetails attaches non-secret structured context.
func (e *Error) WithDetails(details map[string]any) *Error {
	e.Details = details
	return e
}

// DecodeParams unmarshals request parameters into dst. Empty params are treated
// as an empty object.
func DecodeParams(raw json.RawMessage, dst any) *Error {
	if len(raw) == 0 {
		raw = json.RawMessage("{}")
	}
	if err := json.Unmarshal(raw, dst); err != nil {
		return NewError("invalid_params", "The request parameters are invalid.", false)
	}
	return nil
}

// ErrFrameTooLarge marks an overlong input frame.
var ErrFrameTooLarge = errors.New("frame too large")

// FrameTooLargeError implements the error with the configured bound.
type FrameTooLargeError struct{ Limit int }

func (e *FrameTooLargeError) Error() string {
	return fmt.Sprintf("protocol frame exceeds %d bytes", e.Limit)
}
