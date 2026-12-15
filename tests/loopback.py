"""Run with the path to the CLI and optionally an upstream Amadeus artnet.py file."""
import importlib.util
import json
import pathlib
import socket
import subprocess
import sys
import tempfile
import time
import types

exe = pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    root = pathlib.Path(work)
    if len(sys.argv) > 2:
        sys.modules["amadeus"] = types.SimpleNamespace(paths=types.SimpleNamespace(CACHE=root))
        spec = importlib.util.spec_from_file_location("sender", sys.argv[2])
        sender = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(sender)
        source = sender.ArtNetSender("127.0.0.1")
    with subprocess.Popen([exe,"--control","--mock"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as p:
        def request(data=None):
            p.stdin.write(json.dumps(data or {})+"\n")
            p.stdin.flush()
            return json.loads(p.stdout.readline())
        try:
            for _ in range(100):
                state=request()
                if state["online"] and state["network"].startswith("UDP "):
                    break
                time.sleep(.02)
            else:
                raise RuntimeError(state["network"])
            if sys.platform=="win32":
                assert subprocess.run([exe,"--mock"],timeout=5).returncode==5
            sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
            sock.settimeout(2)
            dest=("127.0.0.1",6454)
            sock.sendto(b"Art-Net\0\0\x20\0\x0e\0\0",dest)
            replies=[sock.recv(512) for _ in range(2)]
            assert {r[211] for r in replies}=={1,2}
            assert {r[190] for r in replies}=={0,1}
            expected=[bytes((i*17+k*121+i//256)%256 for i in range(512)) for k in range(2)]
            if len(sys.argv)>2:
                source.send(dict(enumerate(expected)))
                print("Amadeus source",source.sock.getsockname())
            else:
                for i,frame in enumerate(expected):
                    sock.sendto(b"Art-Net\0\0\x50\0\x0e\1\0"+bytes([i,0,2,0])+frame,dest)
            time.sleep(.18)
            result=request()
            assert result["values"]==[list(f) for f in expected]
            assert all(o["updates"] for o in result["outputs"])
            print("Discovery and both 512-slot universes verified")
            request({"test":0,"channel":512,"value":42,"seconds":2})
            time.sleep(.09)
            result=request()
            assert result["values"][0]==[0]*511+[42]
            assert result["values"][1]==list(expected[1])
            assert result["testsAccepted"]==1
            request({"zeroBoth":1})
            time.sleep(.1)
            result=request()
            assert result["values"]==[[0]*512]*2
            assert result["testsAccepted"]==7
            request({"reset":True})
            time.sleep(.09)
            assert request()["values"]==[list(f) for f in expected]
            request({"blackout":True})
            time.sleep(.09)
            assert request()["values"]==[[0]*512]*2
            print("Manual override, both-port test, reset and blackout verified")
        finally:
            p.stdin.close()
            p.wait(timeout=4)
    if sys.platform=="win32":
        import shutil
        binary=root/exe.name
        shutil.copy(exe,binary)
        assert subprocess.run([binary,"--diagnose"]).returncode==3
        (root/"sdk").mkdir()
        (root/"sdk"/"DevKit.dll").write_bytes(b"invalid")
        assert subprocess.run([binary,"--diagnose"]).returncode==3
