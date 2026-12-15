# Runtime design

BridgeDesktop is a Qt Widgets client. A QProcess starts OpenDMXBridge in its own working directory with a JSON configuration. A separate short-lived probe process runs the SDK diagnosis. The console program also works without either Qt development files or a GUI. Its optional manufacturer library has private runtime dependencies on Qt.

## Ownership and timing

Application owns an IDMXBackend, a UniverseManager and two joining threads. Shutdown requests both stops and joins the workers before releasing the backend. The network thread uses IPv4 UDP with Windows exclusive bind, 20 ms idle select and one fixed receive array. It retries bind failures in controlled mode. Discovery schedules up to 16 pending unicast responses with a sub-second jitter. Each enabled port has a separate bound-node reply so Net/Sub-Net can differ. ArtPollReply input is validated and counted. The bridge does not maintain a remote-node directory.

The parser returns non-owning views valid for one datagram. The manager routes into two independent, fixed-size slots, zero-filling short tails. Each port accepts one IP until timeout. Sequence zero disables ordering. Nonzero increments use the 1–255 ring and a forward window of 127. Late or duplicate frames are counted. There is no HTP/LTP merge. After ArtSync from the source, a pending frame waits for the next sync or four-second expiry. There is one sync owner. The first frame before the first sync is immediate.

A short mutex protects state changes, frame snapshots and the routing table. The output worker computes a common pair on a steady-clock deadline and releases the mutex before calling the backend. A slow write can lower both output rates. Late ticks skip catch-up bursts. There is no frame backlog. Loss policy uses the last published timestamp per port. Test values override one port, blackout overrides both. A new USB session clears previous data, sequence and manual tests. Normal output awaits fresh data. Settings persist separately from transient controls.

## Diagnostics

The UI requests snapshots over stdin/stdout at approximately 10 Hz. Each JSON line is a command, with an empty object for a snapshot. No network management service is exposed. Transient commands include address with enabled arrays, blackout, test with channel/value/seconds, zeroBoth with duration, reset and stop. An EOF closes the engine. CLI mode uses Ctrl+C. Logging is to stderr or a bounded 400-block GUI view. Reports include DMX values and network information. Review before sharing.

Packet totals count datagrams, accepted counts validated mapped data, and updates count successful per-port submissions in completed cycles. A partial failure can leave output 1 already changed even when the pair fails. Dashboard latency is the greater of the latest sampled per-port RX-to-worker intervals, excluding physical output and USB completion. The dashboard grid shows the requested software frame. The receive monitor shows the last accepted input including pending sync data.

If a vendor call stalls, the receiver and GUI remain independent. GUI Stop allows five seconds before killing the engine. A forced exit cannot guarantee driver cleanup or loss behavior. The standalone CLI cannot interrupt an unreturning vendor function. The SDK serializes calls. No hard real-time guarantee is offered.

## Adding hardware

Implement open, send and noexcept close from src/backend.hpp. Return only measured capabilities, use one output thread for all device access, accept mask zero as a health check, and throw on failed submissions. Register the factory in main.cpp and add the corresponding backend option to the UI/config schema. Test the device with an analyzer before declaring support.
