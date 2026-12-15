# Troubleshooting

| Observation | Check |
| --- | --- |
| Bind failed 10048 or 10013 | Run Get-NetUDPEndpoint -LocalPort 6454 and inspect OwningProcess. Stop the duplicate listener. Do not enable shared bind to mask a conflict. |
| Bind failed 10049 | The old adapter address is no longer local. Select the new address, save and restart. Reopen the dashboard to refresh the list. |
| Packets but no RX | Verify the actual Port-Address, enabled flag and controller IP. A previous source owns its output until timeout. Polls also count as packets. |
| Values update late | Check ArtSync source, packet age, worker status and controller refresh rate. Missing sync can hold pending frames for four seconds. |
| DLL error 126 | Copy the entire matching lib runtime into sdk. Check dependent DLLs and x64. Keep unrelated DLLs out of this directory. |
| Incompatible SDK | The main DLL hash differs. Verify the vendor archive. Review ABI and version before changing the pin. |
| USB count zero | Check cable, Device Manager hardware IDs, WinUSB binding and other software. OEM support may be absent. |
| Open or capabilities fail | Use only one device. An input-only port, unsupported firmware or OEM restriction needs manufacturer advice. |
| Stalled worker | Make the physical rig safe independently. Stop the bridge. Restart only after checking USB state. Data may remain latched. |
| UI starts but no engine | Keep both EXEs together. Check Logs, the path under Settings and write access. |
| Both counters increase but no light | Inspect physical output with a tester, polarity, termination, fixture mode, address and dimmer. SDK acceptance does not prove a signal. |

Export a report from Diagnostics. It contains values, addresses, timings and messages. The latest engine sample may remain in an export after Stop.
