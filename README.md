# OpenDMXBridge

Local two-output Art-Net™ to USB bridge. C++20 with a standalone CLI, optional Qt 6 dashboard and a simulation backend. Windows x64 is the primary target. No sign-in, telemetry or Internet access at runtime.

**Engineering preview.** The Windows sender-to-mock path is tested. The Eurolite LED PC-Control 1024 has not been connected. Do not rely on this build for a show before measuring both physical lines and rehearsing loss and recovery.

[Deutsch installieren](INSTALLATION-DE.md) · [Install](INSTALLATION.md) · [Hardware evidence](HARDWARE.md) · [Report](REPORT.md)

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
