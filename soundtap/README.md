# Sound tap: copy the game's sound to the network

The game plays its sound on 1 device only, in an exclusive mode. With a USB
headset on the cab, no other program can record the sound, and the video
output carries none. This helper gives the real game sound (music, menus,
hits) to a PC on the network, for a video stream. The player's sound does not
change and gets no delay.

## How it works

The game asks Windows for sound through `dsound.dll`, and uses only 1
function of that file (`DirectSoundCreate8`, number 11). Windows looks for the
file in the game's own folder first. The helper is a `dsound.dll` that:

1. loads the real file from `C:\WINDOWS\system32` and passes each call on, unchanged,
2. sends a copy of each sound block that the game writes, as UDP packets.

The packet layout is in the header of [`dsound.c`](dsound.c).

Facts from the first run (2026-12-01): the game opens the default device with
level 4 (exclusive), makes 1 main buffer (flags `00014009`), and writes
48,000 samples each second, 4 channels, 16 bits, in blocks of about 1,152
bytes. The rear 2 channels are an exact copy of the front 2.

## Build

On a Windows PC with the Visual Studio 2019 build tools (C++, x86):

```
build.bat
```

## Install (over the remote tool, no drive swap)

`D:` on the cab keeps its data, so these steps stay after a power off.

```
python remote\cab.py "mkdir D:\cabfix"
python remote\cab.py "echo 10.0.0.92 9000> D:\cabfix\sound-to.txt"
python remote\cab.py --put soundtap\dsound.dll D:\L44\J\mstrpro\contents\modules\dsound.dll
python remote\cab.py "shutdown -r -t 0"
```

The switch file `D:\cabfix\sound-to.txt` has 1 line: the address and the UDP
port of the PC that listens. The helper reads it when the game opens the sound
device, so a change needs a restart of the cab.

## Listen

- For a test on any PC: `python3 listen.py` plays the sound (needs `ffplay`)
  and prints the packets, the lost packets, and the loudest sample each second.
- For a stream: `soundrelay.py` in the stream server repository gives the
  sound to ffmpeg.

## Turn off, remove

| To do | Command |
|---|---|
| Stop the copy (the helper only passes calls on) | `python remote\cab.py "del D:\cabfix\sound-to.txt"` then restart the cab |
| Remove the helper | `python remote\cab.py "del D:\L44\J\mstrpro\contents\modules\dsound.dll"` while the game does not run, or from a PC with the drive in a bay |

## If the game is silent or does not start

1. Read `D:\cabfix\dsound-log.txt` on the cab (the first 120 lines of calls).
2. Remove the helper and restart. The game then uses the Windows file directly.

## Security

The sound travels with no encryption and no password, to 1 address on your
network. Use it on a home network only.
