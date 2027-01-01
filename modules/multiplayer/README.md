# MEX Multiplayer (initial integration)

This module adds transport contracts, RPC policy, packet framing, spawn and state-sync helpers.
`MultiplayerPeer` is intentionally an abstract transport interface; a concrete TCP/UDP peer must
be supplied before multiplayer sessions can run. `HTTPRequest` currently validates URLs but does
not yet use the engine socket backend. `WebSocketPeer` implements bounded frame encode/decode,
while handshake cryptography and socket attachment remain pending. `TLSOptions` is configuration
only: no TLS provider is linked, and HTTPS is rejected. Do not expose credentials or use this layer
for production networking until TLS, certificate validation, reconnect/backpressure and integration
tests are complete.
