"""cabget.py - copy 1 file from the cab to the server PC as raw bytes.

Usage: python cabget.py REMOTE LOCAL
It sends "type REMOTE" to cabsh.exe and stores the bytes that come back.
"""
import socket, sys
CAB = ("10.0.0.59", 8023)   # address of your cab and port of cabsh.exe; change it for your network

with socket.create_connection(CAB, timeout=10) as s:
    s.settimeout(130)
    s.sendall(("type \"%s\"\n" % sys.argv[1]).encode("cp932"))
    data = b""
    while True:
        part = s.recv(65536)
        if not part: break
        data += part
open(sys.argv[2], "wb").write(data)
print(len(data), "bytes")
