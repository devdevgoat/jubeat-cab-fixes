# Remote command tool for the cab

The cab has no keyboard, and its write filter erases its logs at power off.
`cabsh.exe` is a small program that runs on the cab. It lets one PC on your
network run a command on the cab and read the text that the command prints.
With it, a test takes seconds and needs no drive swap.

| File | Runs on | What it does |
|---|---|---|
| `cabsh.c` | Cab | The tool. Waits on TCP port 8023. |
| `build.bat` | Windows PC | Builds `cabsh.exe` for Windows XP |
| `cab.py` | Server PC | Run 1 command on the cab, or send 1 file |
| `cabget.py` | Server PC | Copy 1 file from the cab |
| `cabshot.sh` | Mac or Linux | Copy 1 picture of the cab's screen, if a capture card and stream relay exist |

## Security

Read this before you install the tool.

- **The tool has no password.** It accepts a connection only from 1 address,
  `ALLOWED` in `cabsh.c`. Each program on that PC can run each command on the cab.
- Use it only on a home network that you control. Do not make port 8023
  reachable from the internet.
- The tool starts only if the switch file `D:\cabfix\remote-on.txt` is on the
  cab. Delete the file to switch the tool off.

## Install

1. In `cabsh.c`, set `ALLOWED` to the address of your server PC. In `cab.py`
   and `cabget.py`, set `CAB` to the address of your cab.
2. Build on a Windows PC with the Visual Studio 2019 build tools (C++, x86):

   ```
   build.bat
   ```

3. Put the tool on the cab's drive. The script
   [`..\headset\apply-headset-fix.ps1`](../headset/apply-headset-fix.ps1) does
   this together with the headset fix. To do it by hand, with the drive in a
   USB bay ([../drive/README.md](../drive/README.md)):
   - Copy `cabsh.exe` to `WINDOWS\` on partition 1.
   - Create `cabfix\remote-on.txt` on partition 3.
   - Make Windows start it: `..\headset\cabstart.bat` has the start line, and
     `apply-headset-fix.ps1` shows how to add the start entry to the cab's registry.
4. Start the cab. The tool answers about 30 seconds after Windows starts.

## Use

Run these on the server PC, in this folder. Python 3 is necessary.

| Task | Command |
|---|---|
| Run a command | `python cab.py "dir D:\"` |
| Send a file | `python cab.py --put cabps.exe C:\WINDOWS\Temp\cabps.exe` |
| Get a file | `python cabget.py D:\cabfix\diag\usb.txt usb.txt` |
| Restart the cab | `python cab.py "shutdown -r -t 1 -f"` |
| Switch the tool off | `python cab.py "del D:\cabfix\remote-on.txt"`, then restart the cab |

Things to know:

- Each call makes 1 connection and runs 1 command line. Join commands with `&`.
- A command that runs longer than 2 minutes is stopped.
- The command gets no keyboard input. A command that asks a question fails or stops.
- A file sent to `C:` is gone after a restart, because of the write filter.
  That is useful for test programs. A file sent to `D:` stays.
- The cab's Windows is Japanese, and its output is in code page 932. `cab.py`
  converts it. If Python reports an encoding error, set `PYTHONIOENCODING=utf-8`
- The cab has no `find`, `tasklist`, or `taskkill`. Use `cabps.exe` from
  [`../soundtest`](../soundtest/).
- To switch the tool on again after you deleted the switch file, create the
  file on the drive in the USB bay.

## How it works

`cabsh.exe` waits for a connection. If the connection comes from `ALLOWED`, it
reads 1 line:

- `PUT <path> <size>`: it stores the next `<size>` bytes as the file `<path>`.
- Any other text: it runs `cmd.exe /c <text>` with no window, and sends back
  what the command prints.

Then it closes the connection. The program uses no C runtime library, so that
a new compiler can build it for Windows XP.

## See the cab's screen

If a capture card on the server PC gets the cab's picture, and a stream relay
(for example MediaMTX) has it, 1 picture of the stream shows the cab's screen:

```
ffmpeg -rtsp_transport tcp -i rtsp://127.0.0.1:8554/jubeat -frames:v 1 -y cab.jpg
```

`cabshot.sh` does this from a Mac or Linux PC through ssh. Set the ssh login
and the stream address at the top of the script. It only reads the stream.

## The game's own log

The game logs almost nothing by default. To get its log for one start:

1. Keep a copy of the 2 files that you change.
2. In `D:\L44\J\mstrpro\contents\prop\avs-config.xml`, change the log level
   from `fatal` to `misc`
3. In `D:\L44\J\mstrpro\contents\gamestart.bat`, add
   ` > D:\game-log.txt 2>&1` at the end of the `modules\launcher` line.
4. Restart the cab, then copy the log: `python cabget.py D:\game-log.txt game-log.txt`
5. Put both files back. The log grows without limit.

Both files are on `D:`, so the remote tool can change them, and the change
stays after a restart.
