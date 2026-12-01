"""listen.py - receive the cab's sound copy from the network, play it, and record it.

The helper dsound.dll on the cab sends the game's sound as UDP packets (see dsound.c).
This script runs on the PC whose address is in D:\\cabfix\\sound-to.txt on the cab.

Use:
    python3 listen.py                 play the sound (needs ffplay, a part of ffmpeg)
    python3 listen.py --save out.raw  also store the raw sound in a file
    python3 listen.py --no-play       only count and store, play nothing

Each second it prints how many packets came, how many were lost, and the loudest sample,
so that you can see sound without ears.
"""
import argparse
import socket
import struct
import subprocess
import time

parser = argparse.ArgumentParser()
parser.add_argument("--port", type=int, default=9000)
parser.add_argument("--save")
parser.add_argument("--no-play", action="store_true")
args = parser.parse_args()

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("0.0.0.0", args.port))
sock.settimeout(1.0)
print("listening on UDP port", args.port, flush=True)

player = None        # ffplay, started when the first packet gives the sound format
save = open(args.save, "wb") if args.save else None
expected = None      # the packet number that must come next
packets = lost = peak = 0
last_print = time.time()

while True:
    try:
        data, _ = sock.recvfrom(4096)
    except socket.timeout:
        data = None
    if data and len(data) > 12:
        number, rate, channels, bits = struct.unpack("<IIHH", data[:12])
        sound = data[12:]
        if expected is not None and number > expected:
            lost += number - expected
        expected = number + 1
        packets += 1
        # The loudest sample of this packet (16-bit, little-endian).
        samples = struct.unpack("<%dh" % (len(sound) // 2), sound[:len(sound) // 2 * 2])
        peak = max(peak, max(abs(s) for s in samples))
        if save:
            save.write(sound)
        if player is None and not args.no_play:
            # With 4 channels, mix front and rear into left and right.
            mix = "pan=stereo|c0=c0+c2|c1=c1+c3" if channels == 4 else "anull"
            layout = {1: "mono", 2: "stereo", 4: "quad"}.get(channels, "stereo")
            player = subprocess.Popen(
                ["ffplay", "-loglevel", "error", "-nodisp", "-fflags", "nobuffer", "-flags", "low_delay",
                 "-probesize", "32", "-analyzeduration", "0",
                 "-f", "s16le", "-ar", str(rate), "-ch_layout", layout, "-af", mix, "-i", "-"],
                stdin=subprocess.PIPE)
            print("format:", rate, "samples/s,", channels, "channels,", bits, "bits", flush=True)
        if player:
            player.stdin.write(sound)
            player.stdin.flush()
    if time.time() - last_print >= 1.0:
        print(time.strftime("%I:%M:%S %p"), "packets", packets, "lost", lost, "loudest", peak, flush=True)
        packets = lost = peak = 0
        last_print = time.time()
        if save:
            save.flush()
