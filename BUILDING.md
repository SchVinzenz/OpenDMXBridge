# Build and verification

CMake 3.24+, Ninja and a C++20 toolchain are required for presets. Windows MSVC users should start an x64 Developer PowerShell. MinGW-w64 GCC 13.1 was used locally. Match Qt's compiler and architecture. The core requires no Qt. CMake downloads a verified nlohmann/json 3.12.0 single header. For offline configuration place that same header in the selected build directory under deps/json.hpp before configuring.

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Use debug in all three commands for a debug core. With Qt 6.5 or later installed, put its bin directory on PATH and point CMAKE_PREFIX_PATH at its prefix.

```powershell
cmake --preset desktop
cmake --build --preset desktop
ctest --preset desktop
python tests/loopback.py build-desktop/OpenDMXBridge.exe
python tests/soak.py build-desktop/OpenDMXBridge.exe 120
cmake --install build-desktop --prefix dist/portable
cpack -G ZIP --config build-desktop/CPackConfig.cmake
```

Add -DDEVKIT_INCLUDE="C:/path/to/include" at configure time to compile-check all loaded signatures against an official devkit.h. No SDK source or import library is necessary for normal builds. Install the private runtime separately. Do not distribute dist/Lokal or build/sdk.

With BUILD_TESTING and BRIDGE_GUI enabled, BridgeDesktop --smoke --verify-tools runs the desktop acceptance test. It uses a separate settings namespace, the exclusive loopback receiver on port 36458 and mock output. The watchdog test expects a dedicated child to exit 6 when a synthetic write stalls. Run python tests/package.py followed by the ZIP path to audit and smoke-test the extracted Windows bundle.

The GitHub workflow runs on pushes, pull requests and manual dispatch. A matching vX.Y.Z tag creates a draft release after the Windows package and all core jobs pass. Review source delivery, notices and hardware claims before publishing.

The ZIP uses windeployqt for Release. For a local optional Windows installer, install NSIS and use cpack -G NSIS --config build-desktop/CPackConfig.cmake. NSIS was not exercised. Verify the installer and Qt source delivery before any publication. Do not publish internal CI artifacts without reviewing notices and matching the Qt version.

For non-Windows systems use cmake -S . -B build -DCMAKE_BUILD_TYPE=Release, cmake --build build and ctest --test-dir build. Add -DBRIDGE_GUI=ON when Qt Widgets and Network are available. Apple and Linux packaging is not provided.

Tests use CTest with self-contained C++ assertions active in Release. The integration suite binds loopback 36454. The Python loopback test needs port 6454 free and accepts an optional second path to a trusted upstream amadeus/dmx/artnet.py. It substitutes only a temporary cache location. The wall-clock soak uses 38458. The accelerated endurance suite advances a logical clock through 24 hours and validates entire frames. BridgeDesktop.exe --smoke uses a separate settings namespace and a mock process on 36458, then saves a window capture and exits. Run tests on a host isolated from live lighting equipment.
