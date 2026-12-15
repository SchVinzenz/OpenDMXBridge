# Configuration reference

Use config.example.json for CLI or create a full file with OpenDMXBridge.exe --save-config config.json. The GUI uses the path under Settings, normally %LOCALAPPDATA%\OpenDMXBridge\BridgeDesktop\config.json. Close the GUI before editing. The GUI saves on start, apply, save and close. Mapping can be applied while running. Restart the engine for other changes. User-interface preferences use QSettings.

| Field | Default | Meaning |
| --- | --- | --- |
| mock | true | false allows live hardware in CLI. Explicit --mock or --usb wins |
| device | 0 | SDK open order 0–255 |
| ip | 127.0.0.1 | Local IPv4 bind, 0.0.0.0 accepts all adapters |
| port | 6454 | UDP 1–65535 |
| name | OpenDMXBridge | Node name 1–63 UTF-8 bytes, prefer short ASCII |
| address | [0,1] | Two independent 15-bit addresses 0–32767 |
| enabled | [true,true] | Enable each output |
| watchdogMs | 5000 | Backend deadline in ms, 1000–60000. See [watchdog behavior](OPERATIONS.md) |
| fps | 40 | Worker cycles 1–60 per second |
| timeout | 2000 | Loss detection in ms, 50–3600000 |
| fade | 1000 | Linear fade in ms after timeout, 1–3600000 |
| loss | hold | hold, blackout, fade or scene |
| scene | two arrays of 512 zeros | Per-output byte values in channel order |

Port-Address = Net × 256 + Sub-Net × 16 + Universe. Mapping both outputs to one address deliberately duplicates data. Reassigning clears affected slots. Disabling a previously nonzero output attempts one zero frame. Devices may keep transmitting. Use a meter.

For an outage scene, export the full file, then edit scene[0][0] for output 1 channel 1 or scene[1][511] for output 2 channel 512. Set loss to scene. Review **all** values against fixture personalities. With no scene data the default is zero. No failsafe frame is sent before the first accepted frame for a new connection. Blackout means every slot zero and is independent of the scene. The example below creates an editable simulation file.

```powershell
.\OpenDMXBridge.exe --save-config config.json
$c = Get-Content -Raw config.json | ConvertFrom-Json
$c.loss = 'scene'
$c.scene[1][511] = 10
$c | ConvertTo-Json -Depth 6 | Set-Content -Encoding utf8 config.json
.\OpenDMXBridge.exe --mock --headless --config config.json --log-level debug
```

CLI exit codes are 0 for normal exit, 2 for arguments or configuration, 3 for SDK errors, 4 for no device in a probe, and 5 for network failure and 6 for watchdog expiry. In live mode an absent device normally triggers retries. --diagnose and --list-devices always address the real SDK.
