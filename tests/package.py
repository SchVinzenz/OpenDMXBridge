"""Check the Windows archive without developer directories on PATH."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

with tempfile.TemporaryDirectory() as work, zipfile.ZipFile(sys.argv[1]) as archive:
    assert archive.testzip() is None
    for name in archive.namelist():
        assert not any(token in name.lower() for token in (
            "/sdk/", "/vendor/", "devkit.dll", "libusb", "drivers.exe", "config.json", ".pdb"))
    archive.extractall(work)
    roots = list(Path(work).glob("*/BridgeDesktop.exe"))
    assert len(roots) == 1
    root = roots[0].parent
    for path in ["BridgeSimulator.exe", "OpenDMXBridge.exe", "ArtSender.exe", "platforms/qwindows.dll",
                 "Qt6Widgets.dll", "docs/OPERATIONS.md", "docs/docs/performance.png", "LICENSE"]:
        assert (root / path).is_file(), path
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join([os.environ["SystemRoot"], str(Path(os.environ["SystemRoot"]) / "System32")])
    for key in list(env):
        if key.startswith("QT_"):
            del env[key]
    startup = subprocess.STARTUPINFO()
    startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
    for name, flag in [("OpenDMXBridge.exe", "--help"), ("BridgeDesktop.exe", "--smoke")]:
        subprocess.run([root / name, flag], cwd=root, env=env, startupinfo=startup, timeout=30, check=True)
    print("Portable package verified")
