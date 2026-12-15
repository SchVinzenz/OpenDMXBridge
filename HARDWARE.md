# Hardware evidence and limits

## Documented

[Steinigke 51860160](https://www.steinigke.de/mpn51860160-eurolite-led-pc-control-1024.html) describes PC-Control 1024 as a two-universe USB interface. The [archived Eurolite manual](https://manualzz.com/doc/4550103/eurolite-pc-control-512--1024-usb-interface-user-manual) uses CQ names in the Windows driver instructions. The [Chromateq range](https://www.chromateq.com/usb-interface/) includes 1024-channel interfaces. Neither the common capacity nor the CQ label identifies the board revision or proves firmware compatibility.

The [SDK page](https://www.chromateq.com/sdk/) offers a Device USB Communication kit separate from the UDP/JSON application API. We downloaded [CQDevKit 2026](https://filedownload.chromateq.com/SDK/CQDevKit%202026.zip) and compared it with the supplied archive. Both SHA-256 values were 8DA79863F5BE5C3A93BBBD9C5FBEA9B909E0A71C486F2764C0A870260719E45C. Analysis used the v4.0 manual, Windows README, include/devkit.h, lib/DevKit.def, actual PE imports and exports, and the README C usage example. The Windows kit provides DevKitTest as a compiled application. The separate JSON sample is unrelated to direct USB.

* Windows 10+ AMD64, native C cdecl, status as int. PE machine 0x8664, 19 named exports. No fixed PE version resource was found. We pin the reviewed DevKit.dll SHA-256 to 7C09B1BEC07395BBFD0931947E1DBBBB250CE5502A4776E3C0CA3A30B3A6EFE8. New versions require manual review. DevKit.lib and libDevKit.dll.a are provided for linking. Neither is required here. There is no x86 DLL in this Windows kit.
* The matching DLL imports Qt 6 Core, GUI, Network, Widgets, XML, MinGW runtime, libusb and Windows libraries. Keep the entire trusted DLL set together. The SDK runs in a separate process from the dashboard. The executable loads its absolute sdk/DevKit.dll with DLL-load-directory and System32 search flags. The hash checks the main DLL only. Restrict write access to the application, SDK directory and dependencies.
* SDK README documents WinUSB VID 0483 PID A1DF for supported interfaces. These identifiers have **not** been observed on this Eurolite. Do not force a driver based on product appearance.
* The vendor documents V1 and V2 detection on first open. They cannot be mixed in one session. Ports default to output where supported. The bridge checks capabilities and actual directions of ports 0 and 1. V1 can have an input-only last port. No key, timing, persistent configuration or firmware writes are made.
* Discovery returns a count. The OpenUsbDevice API opens the next available unit. Selecting index N also opens earlier units. Index order can change after reconnection. There is no model or serial getter in this header. Use a single device. Firmware fields are printed in API order. The SDK reports success/failure without detailed device error text.
* The manual describes a universal macOS 13+ library. This build implements the USB path on Windows x64 only. Linux and macOS use simulation.

## Hypothesis

A legacy CQ OEM using the vendor V1 protocol is plausible. There is no model-specific proof in the reviewed SDK. A matching USB ID alone would still leave protocol, OEM authorization and simultaneous output capability unresolved.

## Observed

The real library loaded under Windows x64, all 11 required entry points resolved, initialization and enumeration ran, and count was zero. No interface was connected. Open, firmware read, direction checks, writes, disconnect/recovery and actual line timing remain untested on hardware. See [field checks](INSTALLATION.md). There is no assumption of OEM identity or SDK redistribution rights.
