# Technical delivery report • 15 December 2026

## Version 0.2.0

Windows x64 Release passed all nine CTest cases. The desktop test starts an isolated Qt smoke profile, checks backup validation and rollback, launches a mock receiver through the assistant on test port 36458, observes unmapped addresses 21 and 22, applies a reviewed patch, checks output counters, captures live charts and verifies that show lock blocks edits while blackout still zeros both outputs. A second sender is represented in the source conflict test. A deliberately stalled backend exceeded a one-second deadline and exited with code 6. Physical USB hangs have not been tested.

The separate simulator previously received 40 frames on each output from the installed Amadeus 1.11.0 engine. Its eight displayed dimmer values were checked. The original measurements below describe the earlier build.

## Version 0.1.0

**Windows x64 engineering preview.** The bridge is operational through the simulation backend. Qualification of the Eurolite LED PC-Control 1024 (51860160) remains open. The interface was intentionally unplugged.

## Built locally

Windows x64, MinGW-w64 GCC 13.1, Ninja, CMake 4.5.1, Qt Base 6.11.2. Release core, OpenDMXBridge.exe, ArtSender.exe, BridgeTests.exe and BridgeDesktop.exe compiled. The SDK declarations used for runtime loading were checked at compile time against the supplied Windows header. A separate Debug build without Qt and without the header also compiled. MSVC, macOS, Linux, GitHub-hosted CI and the optional installer were not run locally.

## Executed

| Check | Result |
| --- | --- |
| Release CTest | 6/6 passed. Parser, routing, loss policies, config, UDP integration and endurance |
| Debug CTest | 5/5 selected passed. Accelerated endurance excluded in Debug |
| Full-frame comparisons | Both 512-slot patterns compared at MockBackend, with start/stop, simulated disconnect and reconnect. Stale input was discarded |
| Accelerated endurance | 3,456,000 cycles, two universes per cycle, logical day at 40 Hz. No physical device or real-day run |
| Real-time loopback soak | 120 seconds, 9,600 packets accepted, zero malformed or dropped, 4,784 successful mock updates per output. About 39.9 updates/s on this host |
| Amadeus sender | Upstream ArtNetSender with a temporary cache location on the same Windows machine. All 1,024 values matched over 127.0.0.1 UDP 6454. Full Amadeus application not exercised |
| Discovery and conflict | Two bound replies on loopback. Another exclusive receiver received Windows 10048 as expected |
| Control protocol | Manual channel 512 override, isolation, two-port zero test, reset and blackout checked with Mock |
| SDK | Official archive matched local SHA-256. Actual DLL loaded, required functions resolved. Count zero, exit 4. Missing and incompatible libraries rejected with exit 3 |
| GUI | Native Windows smoke launch with separate mock engine and dashboard capture. Full manual interaction and autostart not tested |

The soak and Debug checks preceded the final diagnostic counter additions. Release tests and the Amadeus loopback were repeated with the counters. Tests cover a two-output Art-Net subset. No general Art-Net certification, hardware support claim, OEM registration or production readiness is implied. Broadcast on a real LAN, controller discovery in Amadeus, standby behavior, physical timing, tray operation, different monitors and multi-device recovery remain field checks.

## Handoff

Launch dist/Lokal/BridgeDesktop.exe for this workstation. For a fresh install use the ZIP and copy the matching Windows SDK lib DLLs into sdk as explained in [Installation](INSTALLATION.md). No driver was installed or changed. The default simulation needs no SDK files. For Amadeus use manual Art-Net unicast 127.0.0.1:6454 and map Port-Addresses 0 and 1, adjusting to 1 and 2 only if required by the sender.

Before live use, follow the [German checklist](INSTALLATION-DE.md). Confirm the actual USB IDs, driver, device opening, firmware, two output-capable ports and independent external measurements on both lines. Exercise loss, hot unplug, reconnection and stop with safe equipment. A software success cannot confirm DMX voltage, timing or fixture response.
