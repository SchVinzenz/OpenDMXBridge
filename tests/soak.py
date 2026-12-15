"""Wall-clock two-universe soak. Run only on an isolated loopback port."""
import json
import pathlib
import socket
import subprocess
import sys
import time
import tempfile

duration = int(sys.argv[2]) if len(sys.argv)>2 else 120
port=38458
sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
exe=pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as work:
    pathlib.Path(work,"config.json").write_text(json.dumps({"port":port}))
    with subprocess.Popen([exe,"--config","config.json","--control","--mock"],cwd=work,stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as p:
        def status():
            p.stdin.write("{}\n")
            p.stdin.flush()
            return json.loads(p.stdout.readline())
        try:
            time.sleep(.5)
            s=status()
            assert s["online"] and s["network"]==f"UDP 127.0.0.1:{port}"
            start=time.monotonic()
            for n in range(duration*40):
                seq=n%255+1
                for i in range(2):
                    data=b"Art-Net\0\0\x50\0\x0e"+bytes([seq,0,i,0,2,0])+bytes([i+1,seq])*256
                    sock.sendto(data,("127.0.0.1",port))
                time.sleep(max(0,start+(n+1)*.025-time.monotonic()))
                if n%40==39:
                    s=status()
                    for i,f in enumerate(s["values"]):
                        assert f[::2]==[i+1]*256
            time.sleep(.1)
            s=status()
            print(time.monotonic()-start,s["packets"],s["invalid"],[(o["accepted"],o["updates"],o["dropped"]) for o in s["outputs"]])
            for i,f in enumerate(s["values"]):
                assert f==[i+1,seq]*256
                assert s["outputs"][i]["accepted"]==duration*40
        finally:
            p.stdin.close()
            p.wait(timeout=4)
