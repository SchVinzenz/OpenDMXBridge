# Windows 10 / 11 x64

Extract the complete folder into a directory controlled by your account. Launch BridgeDesktop.exe. The executable next to it, OpenDMXBridge.exe, owns the socket and optional USB device. Mock is the initial default. Use Start to begin, Stop to close, and minimize to hide in the tray when available. Click the tray icon to restore. The optional sign-in setting starts only the dashboard. Change language under Settings and reopen the dashboard.

## Network and Amadeus

1. Set Network to 127.0.0.1 and port 6454. Set output 1 to 0 and output 2 to 1. Enable both. Apply mapping and start in Mock.
2. Follow the [Amadeus guide](https://www.amadeusdmx.com/docs) under File → New Set → DMX Output. Select Node address, Art-Net and 127.0.0.1. Assign two universes to this node in output order. Patch one known channel in each. Check actual Port-Addresses in use. For senders starting at 1 select 1 and 2 in the bridge.
3. Verify both counters, last-frame ages and individual values. For a second PC use the bridge adapter's IPv4 address as receiver and destination. Use 0.0.0.0 on the bridge for legacy directed broadcast on an isolated network. Restrict inbound UDP 6454 to trusted controllers. IPv4 Art-Net has no authentication. Do not expose it to the Internet.

The [upstream Python sender](https://github.com/mathijs-b2m/AmadeusDMX/blob/c82f8ab6b5d22d306174580abb6b89dd8dbfb09b/amadeus/dmx/artnet.py) uses a UDP socket with an OS-assigned source port. This sender passed a same-host test. Other releases or discovery components may bind 6454. Use manual unicast if discovery fails.

## USB preparation

1. Get the [official USB SDK](https://www.chromateq.com/sdk/). Extract the Windows 2026.11.12 ZIP inside CQDevKit 2026. Copy the **contents** of lib into a new sdk directory beside OpenDMXBridge.exe. Alternatively run Install-LocalSdk.ps1 -Lib 'C:\path\to\lib' -App 'C:\path\to\bridge' from PowerShell using the script's full path. Keep Qt runtime files in their respective directories.
2. Disconnect fixtures. Connect only this interface. Open Device Manager → Properties → Details → Hardware IDs. Record the full VID/PID, driver provider and device name. If the ID differs from the SDK README, consult the manufacturer before changing anything. For an exact match with a missing driver, verify the publisher and follow the vendor README for Driver/usb dmx drivers.exe with administrative privileges. Preserve your existing driver and setup. Do not replace a working OEM driver without confirmation of compatibility.
3. Close competing lighting software. Run OpenDMXBridge.exe --list-devices. With the bridge stopped, use Diagnostics or --diagnose to open and inspect the device. Opening may switch it to output mode. No test frame is sent by these commands.
4. Save the diagnostic report. Select Chromateq USB, index 0 and Start only when prepared for real data.

## Physical verification

Isolate the rig and use a DMX analyzer or a known, safely patched dimmer. Confirm how zero values behave. Stop the sender. In Diagnostics choose output 1, channel 1, a known safe value and a short duration. Confirm, measure and reset. Repeat on channel 512, then repeat both checks on output 2 while observing the other port. Verify both-zero mode only if appropriate. With both lines monitored, feed two different constant values from the controller. Check that they remain separate. Verify loss of each network universe, adapter changes, USB unplug/replug, Stop, application exit and recovery. Confirm actual DMX frame rate with a meter.

Steps 7–9 show backend acceptance for confirmed tests. Both ports are written sequentially in one worker cycle. Physical simultaneity and fixture behavior require external observation. A test temporarily overrides its selected port with a full frame. Unset channels start at zero. The other port stays live. When the test ends the normal signal or loss policy resumes, or zero is sent after a nonzero test with no input. Stop can interrupt a test before reset. Never depend on this software as an emergency stop.
