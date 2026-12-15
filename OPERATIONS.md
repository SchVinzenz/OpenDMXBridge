# Operating the bridge

## Connection setup

Start **Connection setup** in the desktop app. The local mock button saves loopback, port 6454, enabled outputs 0/1 and Mock in the current profile. Export a backup first to keep other settings. Stop BridgeSimulator and competing UDP listeners first. Select a different adapter on Network for a LAN sender. Use the main Start button for custom network settings.

In Amadeus configure a two-output Art-Net node on 127.0.0.1 with first universe 0. Send a fixture test. Check both lines in the assistant. The check marks correspond to bind, backend availability and recent input per output. TX counts completed backend submissions. Test real line output independently. To use USB, stop the mock engine, isolate the rig, follow [installation](INSTALLATION.md), open Diagnostics, then select Hardware and confirm live output on Start.

## Art-Net sources and detection

The source table shows up to 64 recently observed combinations of sender IPv4 address and 15-bit Art-Net universe, including unmapped traffic. It records valid ArtDmx before routing. RX includes duplicates there. Full tables replace the least recently seen entry. The three-second discovery window is separate from the configurable loss timeout.

With one active universe, review proposes it for output 1 and leaves output 2 untouched. With two unique active universes the smaller address comes first. Multiple active senders on the same address or more than two active universes require manual review. **Review suggested patch** fills the Mapping form. **Apply mapping** changes live routing. Like other form edits a draft also persists on save, restart or close. Verify enabled outputs and their order. The bridge never silently switches live routing based on detection.

## Performance

The five charts retain the last 60 samples taken about once per second. Output 1 uses a solid line and output 2 a dashed line. Each chart scales to its own peak. RX is accepted ArtDmx per second per output. TX counts completed software submissions per second. Repeated held frames can make TX exceed RX. Neither counter measures the physical DMX refresh rate.

Sequence gaps estimate missing packets from forward increments on the 1–255 ring. Zero disables sequence accounting. Sender restarts or shared counters can also cause jumps. Rejected duplicates, late packets and competing sources are counted separately from gaps. Jitter is the exponentially smoothed absolute difference between consecutive accepted interarrival intervals, with weight 1/16 after the first variation. Latency is the last measured receive-to-worker delay, before the USB write. Missing or stale timing samples appear as gaps. Remapping resets the affected output counters. The history resets on engine start.

## Watchdog and show lock

The isolated CLI monitors backend calls on a separate thread. A stalled send, connection check or close terminates that process with exit 6 after watchdogMs (default 5000, valid 1000–60000). Device open allows at least 15 seconds, the standalone diagnostic probe at least 20 seconds. Detection polls every 50 ms. The dashboard logs the timeout and offers Restart. Inspect the interface first. USB output requires renewed confirmation and fresh input. Ordinary reported USB errors follow the existing retry path. A process exit cannot cancel a stuck kernel driver or clear a latched physical output.

**Show mode** disables Stop, close, patch changes, hardware settings, active tests and restore while leaving monitoring and Blackout available. End manual tests first. Unlock requires confirmation. Engine exit releases the lock. A blackout sends zeros, which may move fixtures.

## Backup

Export operational JSON including scenes on Backup. Appearance, login preferences, counters and transient tests are excluded. Stop before import. Size is limited to 1 MiB. Validation precedes replacement. The previous profile is saved as previous.json and can be restored. Keep separate dated exports for longer retention. A restored profile never starts output on its own.

## Optional simulator

BridgeSimulator starts a dedicated mock engine on 127.0.0.1:6454 and displays four dimmers per output on channels 1, 2, 3 and 512. It cannot run alongside another receiver on that address. The optional tools/amadeus_simulation.py helper uses the installed Amadeus 1.11.0 Python engine and its own runtime. The install argument adds an opendmx-simulation device, set and rig in the selected AMADEUS_DATA folder. It does not select them. Use send only with the isolated mock listener verified. No Amadeus source is bundled.
