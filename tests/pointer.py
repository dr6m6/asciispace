"""Keep a pointer attached to our isolated headless seat across swaymsg calls."""
import os
from pathlib import Path
import socket
import signal
import struct
import time
import sys

runtime = Path(os.environ["XDG_RUNTIME_DIR"])
assert runtime == Path.home() / "run" and Path.home().parent == Path.cwd() / "build"
client = socket.socket(socket.AF_UNIX)
client.connect(str(runtime / os.environ["WAYLAND_DISPLAY"]))
stream = client.makefile("rb")

def request(obj, op, payload):
    client.sendall(struct.pack("=IHH",obj,op,len(payload)+8)+payload)

request(1,1,struct.pack("=I",2))  # wl_display.get_registry
while True:
    obj,op,size = struct.unpack("=IHH",stream.read(8))
    data = stream.read(size-8)
    if obj!=2 or op!=0:
        continue
    name,length=struct.unpack_from("=II",data)
    if data[8:8+length] == b"zwlr_virtual_pointer_manager_v1\0":
        request(2,0,data[:-4]+struct.pack("=II",1,3))
        request(3,0,struct.pack("=II",0,4))
        request(4,1,struct.pack("=IIIII",1,960,540,1920,1080))
        request(4,4,b"")
        break
def event(op,*values):
    ticks=int(time.monotonic()*1000) % 2**32
    request(4,op,struct.pack("=I"+"I"*len(values),ticks,*values))
    request(4,4,b"")

if __name__=="__main__" and len(sys.argv)==1:
    # The parent shell stops the pointer in its EXIT trap.
    signal.pause()
elif __name__=="__main__":
    y,end=map(int,sys.argv[1:])
    def send(op,*values):
        event(op,*values)
        time.sleep(.045)
    send(1,1190,y,1920,1080)
    send(2,272,1)
    for i in range(1,9):
        send(1,1190+(end-1190)*i//8,y,1920,1080)
    send(2,272,0)
    time.sleep(.2)
