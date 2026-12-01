# Test programs for the cab

Two small programs for Windows XP. Send them to the cab with the remote tool
and run them there. See [../remote/README.md](../remote/README.md).

| Program | What it does |
|---|---|
| `cabaudio2.exe` | Lists the volume controls, and plays test tones in the ways the game uses sound |
| `cabps.exe` | Lists the programs that run on the cab, and stops one by name |

## Build

On a Windows PC with the Visual Studio 2019 build tools (C++, x86):

```
build.bat
```

The programs use no C runtime library, so that a new compiler can build them
for Windows XP.

## cabps.exe

```
cabps.exe                      list all running programs
cabps.exe stop launcher.exe    stop the game
```

The game is `launcher.exe`. The cab often restarts by itself about 1 minute
after the game stops.

## cabaudio2.exe

Words on the command line select the tests:

| Word | Test |
|---|---|
| `mixer` | List the volume and mute controls of each sound device |
| `keep` | Open the default DirectSound device, leave the speaker mode as it is, play a 2-second tone |
| `stereo`, `quad` | The same, but set the speaker mode to stereo or to 4 channels first |
| `buf4` | Use a 4-channel sound buffer |
| `front`, `rear` | With `buf4`: put the tone only on the front pair or only on the rear pair |
| `primary` | Also set the format of the primary buffer, as the game does |
| `wp` | Ask for the exclusive mode (write to the primary buffer), as the game does |
| `hw` | Create the primary buffer with the same flags as the game |
| `sweep` | With `wp buf4`: 3 s low tone on the front pair, 2 s silence, 3 s high tone on the rear pair |
| `dev1`, `dev2`, `dev3` | Use the 1st, 2nd, or 3rd DirectSound device, not the default |

Example: the game's own sound start, on the default device.

```
python cab.py "C:\WINDOWS\Temp\cabps.exe stop launcher.exe"
python cab.py "C:\WINDOWS\Temp\cabaudio2.exe quad wp hw buf4"
```

## Rules

- **Stop the game first.** The game holds the sound system in an exclusive
  mode. While it runs, each test tone fails with "buffer lost" (`88780096`).
- **Never run a sound test at cab start.** The game was silent each time a
  test program opened the sound device before the game did. Restart the cab
  after a test session.
- **Ask 1 yes or no question for each test sound.** A person can't count
  several similar tones with certainty.
