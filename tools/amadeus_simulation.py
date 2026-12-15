"""Run with the installed Amadeus engine on PYTHONPATH and AMADEUS_DATA set."""
import json
import sys
import time
from amadeus import paths
from amadeus.dmx import devices, outputs
from amadeus.rig import store, loader

name = "opendmx-simulation"
device = dict(id=name, name="OpenDMXBridge Simulation 1024", type="artnet",
              ip="127.0.0.1", udp_port=6454, first_universe=0, outputs=2)
patch = dict(description="OpenDMXBridge Simulation | 8 PAR 64", director="rules",
             artnet=dict(ip="127.0.0.1", port=6454, fps=40),
             safety=dict(master=1.0, max_flash_hz=1, allow_fast_strobe=False),
             dmx={str(u):dict(device=name, output=u) for u in (1,2)}, fixtures=[])
places = {}
rig = dict(description="OpenDMXBridge Simulation | 2 x 4 PAR", placements={name:places},
           stage=dict(width_m=10, ceiling_m=7, room_depth_m=15),
           trusses=[dict(id=f"bar{u}",type="quatro",length_m=9,x_m=5,y_m=-u*2,z_m=5) for u in (1,2)])
for u in (1,2):
    for i,channel in enumerate((1,2,3,512)):
        key=f"par{u}_{channel}"
        patch["fixtures"].append(dict(id=key,fixture="generic/par-64",mode="1ch",universe=u,address=channel))
        places[key]=dict(x=.2+.2*i,y_m=-u*2,z_m=4.58,mount="hang",truss=f"bar{u}",
                         truss_pos_m=-3+i*2,truss_side="under")

if sys.argv[1:] == ["install"]:
    known=devices.load()
    if device not in known:
        if any(d["id"]==name for d in known):
            raise ValueError("Device name already used")
        if errors:=devices.save(known+[device]):
            raise ValueError(errors)
    for folder,doc in (("sets",patch),("rigs",rig)):
        file=paths.CONFIG/folder/(name+".json")
        if not file.exists():
            with file.open("x",encoding="utf-8") as f:
                json.dump(doc,f,indent=2)
        elif json.loads(file.read_text(encoding="utf-8"))!=doc:
            raise ValueError("Preserving existing file "+str(file))
show=loader.load_rig(store.Selection(rig=name,set=name))
assert len(show["fixtures"])==8
assert device in devices.load()
assert [outputs.wire_universe(show,u) for u in (1,2)]==[0,1]
print(outputs.describe(show), len(show["fixtures"]), "fixtures")
if sys.argv[1:]==["send"]:
    # Only for the local simulation, with the exclusive loopback receiver verified.
    out=outputs.open_output(show,owner=True)
    if not isinstance(out,outputs.ArtNetOutput) or out.sender.addr!=("127.0.0.1",6454):
        raise ValueError("Expected local simulation")
    frames={1:bytes([210,140,80])+bytes(508)+bytes([40]),2:bytes([40,80,140])+bytes(508)+bytes([210])}
    try:
        for i in range(40):
            out.send(frames)
            time.sleep(.025)
    finally:
        out.close()
