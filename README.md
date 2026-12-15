# OpenDMXBridge

[![Build and test](https://github.com/SchVinzenz/OpenDMXBridge/actions/workflows/build.yml/badge.svg)](https://github.com/SchVinzenz/OpenDMXBridge/actions/workflows/build.yml) · [MIT](LICENSE) · [Changelog](CHANGELOG.md) · [Hardware matrix](HARDWARE.md)

Local two-output Art-Net™ to USB bridge. C++20 with a standalone CLI, optional Qt 6 dashboard and a simulation backend. Windows x64 is the primary target. No sign-in, telemetry or Internet access at runtime.

**Engineering preview.** The Windows sender-to-mock path is tested. The Eurolite LED PC-Control 1024 has not been connected. Do not rely on this build for a show before measuring both physical lines and rehearsing loss and recovery.

[Deutsch installieren](INSTALLATION-DE.md) · [Install](INSTALLATION.md) · [Hardware evidence](HARDWARE.md) · [Report](REPORT.md)

## What's in 0.2.0

| Tool | Purpose |
| --- | --- |
| Connection setup and Art-Net sources | Check sender IPs, spot conflicts and review suggested universe mappings |
| Performance | Compare input, output, jitter, sequence gaps and latency across two ports |
| Show mode and USB watchdog | Guard the controls and isolate a stalled backend |
| Backup | Export a validated JSON profile or undo a restore |
| BridgeSimulator | See eight virtual dimmers respond to Amadeus without USB |

![Two outputs in the performance monitor](docs/performance.png)

Windows desktop test with Mock. The test deliberately skips every ninth packet on the second output. [Operator guide](OPERATIONS.md) · [Source detection screenshot](docs/sources.png)

## Quick start

Download the Windows artifact from a successful [build](https://github.com/SchVinzenz/OpenDMXBridge/actions/workflows/build.yml) or [build locally](BUILDING.md). The proprietary SDK is excluded.

1. Extract the entire ZIP. Start **BridgeDesktop.exe**, select Hardware → Mock and click Start.
2. In Amadeus select Art-Net, Node address, 127.0.0.1. Send Port-Addresses 0 and 1 to UDP 6454. Watch the two RX counters and hover over the grids. The dashboard shows worker values. DMX Monitor displays the most recent accepted input.
3. For an isolated demo, close every live receiver and run the following in a terminal in the extracted directory while the dashboard is running in simulation.

```powershell
.\ArtSender.exe --confirm-mock 6454 0
```

This sends changing data for five seconds to loopback. The sender cannot identify the listener. Never run it against a live bridge.

For console-only operation stop the dashboard bridge first.

```powershell
.\OpenDMXBridge.exe --help
.\OpenDMXBridge.exe --mock --headless --config config.example.json --log-level debug
```

Ctrl+C stops the console. Hardware setup is separate. A zero frame can cause movement. Stop closes the device without forcing a scene. A fixture or interface may latch its last values.

## Resources

[Configuration](CONFIGURATION.md) · [Build and test](BUILDING.md) · [Design](ARCHITECTURE.md) · [Troubleshooting](TROUBLESHOOTING.md) · [Contributing](CONTRIBUTING.md) · [Changes](CHANGELOG.md) · [Notices](THIRD_PARTY_NOTICES.md)

MIT for project code. Art-Net™ Designed by and Copyright Artistic Licence.
