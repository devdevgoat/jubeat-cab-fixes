# jubeat cab fixes

Fixes and helper tools for a jubeat festo arcade cab that runs at home against
a local game server. Each fix was found on one real cab; this repository
records the cause, the fix, and the tools, so that nobody has to find them again.

The repository has no game files and no Microsoft files. You need your own cab
and its drive.

| Folder | What it does | Start here |
|---|---|---|
| [`covers`](covers/) | Gives the 49 extra songs their covers and titles in song select | [covers/README.md](covers/README.md) |
| [`headset`](headset/) | Makes the cab's Windows XP play the game on a USB headset (Sony INZONE H9 / H7) | [headset/README.md](headset/README.md) |
| [`remote`](remote/) | A small remote command tool: run commands on the cab from a PC, send and get files, see the screen | [remote/README.md](remote/README.md) |
| [`soundtest`](soundtest/) | Test programs for the cab: list sound devices, play test tones, list and stop programs | [soundtest/README.md](soundtest/README.md) |
| [`drive`](drive/) | Scripts to work on the cab's drive in a USB bay on a Windows PC | [drive/README.md](drive/README.md) |

## The setup that these tools assume

| Machine | Address in the examples | Role |
|---|---|---|
| Cab | `10.0.0.59` | jubeat festo cab. Windows XP Embedded SP3, Japanese. |
| Server PC | `10.0.0.92` | Windows 10 or 11 PC on the same network. It runs the game server, has a USB bay for the cab's drive, and runs the scripts in this repository. |

The addresses are set in 3 places: `ALLOWED` in `remote/cabsh.c`, and `CAB` in
`remote/cab.py` and `remote/cabget.py`. Change them for your network.

The drive scripts find a drive by its size in bytes. The default is the size
of one 60 GB drive; give your size with `-Size`.

## Facts about the cab's Windows

These facts shape each fix. Each one cost time to find.

- **A write filter protects `C:`.** The cab forgets each change to `C:` and to
  the registry at power off. A fix must be written to the drive while it is in
  a USB bay on a PC, or it must run again at each start. The other partitions
  keep their data.
- **Partitions.** Partition 1 is Windows (`C:` on the cab). Partition 3 is the
  game (`D:`). Partitions 4 and 5 are `E:` and `F:`.
- **The maker's start scripts in `C:\konami` are encrypted.** You can't read or
  change them from a PC.
- **The game's start file is not protected:** `D:\L44\J\mstrpro\contents\gamestart.bat`
- **Few command tools exist.** There is `cmd`, `reg`, `ping`, `xcopy`,
  `shutdown`, `cscript`. There is no `find`, `findstr`, `tasklist`, `taskkill`,
  `net`, or `sc`. Use `soundtest/cabps.c` for the program list.
- **No signature check for drivers.** Windows installs a setup file from
  `C:\WINDOWS\inf` with no question, if the file matches the device.
- **The cab's log dates are in Japan time.**

## The usual order of work

1. Power off the cab and put its drive in the USB bay of the server PC.
2. Bring the drive online: [drive/README.md](drive/README.md)
3. Run a fix script, for example `covers\apply-cover-fix.ps1`
4. Make the drive safe to pull, put it back, and start the cab.
5. If the remote tool is on the drive, do all later tests over the network.

## Mistakes to avoid

- **Do not test at cab start.** A test program that played beeps at start made
  the game silent on all outputs, with no error in the game's log. Finding that
  took longer than all 3 real causes together. See [headset/README.md](headset/README.md).
- **Do not edit the cab user's registry file (`NTUSER.DAT`) from a PC.** After
  one such edit, the start entry did not run on the next start. The `SOFTWARE`
  file accepts edits from a PC.
- **Do not trust a listening test with more than 1 question.** Play 1 sound,
  then ask 1 yes or no question.
- **Do not run `mplay32.exe` on the cab.** It shows a question that nobody can
  answer without a keyboard.
- **Do not pull a drive that is online**, and do not skip the offline script.

## Open items

- **Game sound in a video stream.** The game plays on 1 sound device only, in
  an exclusive mode, so no program on the cab can copy its sound. One idea:
  the stream page plays the song in step with the game, from live play data.
- **Second start with the headset.** Game sound in the headset was confirmed
  on 1 start with the test parts removed.
