"""cab.py - send 1 command or 1 file to the jubeat cab's remote command tool (cabsh.exe).

Run this on the server PC, the only PC that the tool accepts (ALLOWED in cabsh.c).
    python cab.py "dir D:\\"                 run a command, print its output
    python cab.py --put LOCAL REMOTE          copy the file LOCAL to the cab as REMOTE
The cab's Windows is Japanese, so the output is read as code page 932.
"""
import socket, sys

CAB = ("10.0.0.59", 8023)   # address of your cab and port of cabsh.exe; change it for your network

def talk(first_line, body=b""):
    with socket.create_connection(CAB, timeout=10) as s:
        s.settimeout(130)
        s.sendall(first_line.encode("cp932") + b"\n" + body)
        out = b""
        while True:
            part = s.recv(65536)
            if not part:
                break
            out += part
    return out.decode("cp932", "replace")

if len(sys.argv) == 4 and sys.argv[1] == "--put":
    data = open(sys.argv[2], "rb").read()
    reply = talk("PUT %s %d" % (sys.argv[3], len(data)), data)
elif len(sys.argv) == 2:
    reply = talk(sys.argv[1])
else:
    reply = __doc__
sys.stdout.buffer.write(reply.encode("utf-8", "replace"))
