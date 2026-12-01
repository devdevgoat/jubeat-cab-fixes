# USB headset on the cab

This fix makes the cab play the game's sound on a USB headset. It was made
for the Sony INZONE H9 / H7 wireless headset (USB dongle `054C:0E53`). The same
steps work for other standard USB sound devices, with 2 values changed.

## Symptom

With the dongle plugged in, the cab shows the "new hardware" screen at each
start, and the headset stays silent.

## Causes

| # | Cause | Fix |
|---|---|---|
| 1 | The cab's Windows XP has no USB sound driver | Add Microsoft's `usbaudio.sys` and the setup file `cabusbaudio.inf` |
| 2 | The dongle has a serial port function with no driver, so the "new hardware" screen stays | `cabnodriver.inf` marks that function as "no driver needed" |
| 3 | Windows has a fixed default sound device, "Realtek HD Audio output", and the game plays on the default device | `cabstart.bat` sets the default to the headset at each start, only if the dongle is there |

## Files

| File | Goes to (on the cab) | Purpose |
|---|---|---|
| `driver\usbaudio.sys` (not in git) | `C:\WINDOWS\system32\drivers` | Microsoft's USB sound driver |
| `cabusbaudio.inf` | `C:\WINDOWS\inf` | Tells Windows to use that driver for USB sound devices |
| `cabnodriver.inf` | `C:\WINDOWS\inf` | Marks the dongle's serial port as "no driver needed" |
| `cabstart.bat` | `C:\WINDOWS` | Runs at each start. Makes the headset the default device. Starts the remote tool. |
| `cabdiag.bat` | Run on demand | Saves the cab's driver and sound records |
| `apply-headset-fix.ps1` | Run on the server PC | Puts all of the above on the drive |

## Get the driver

`usbaudio.sys` is a Microsoft file and is not in this repository. You need
version 5.1.2600.5512 (60,032 bytes), which is the version of the other
drivers of the cab.

1. Download Windows XP Service Pack 3, Japanese, from Microsoft (341 MB):
   `http://download.windowsupdate.com/msdownload/update/software/svpk/2008/04/windowsxp-kb936929-sp3-x86-jpn_e0fc34cfa52d270b3c79a68af8fa358244f7419e.exe`
2. Check that Microsoft signed the file: file properties, **Digital Signatures**.
3. Unpack it. This does not install it: `xpsp3-jpn.exe /q /x:C:\temp\sp3`
4. Unpack the driver: `expand C:\temp\sp3\i386\usbaudio.sy_ usbaudio.sys`
5. Put `usbaudio.sys` in `headset\driver`

The service pack does not have Microsoft's setup file `wdma_usb.inf`. That is
why `cabusbaudio.inf` exists.

## Apply

1. Bring the drive online: [../drive/README.md](../drive/README.md)
2. Run one of these:

   ```
   powershell -ExecutionPolicy Bypass -File apply-headset-fix.ps1
   powershell -ExecutionPolicy Bypass -File apply-headset-fix.ps1 -NoRemoteTool
   ```

   The first form also installs the remote command tool. Build it first; see
   [../remote/README.md](../remote/README.md).
3. Make the drive safe to pull.

The script keeps a copy of the cab's `SOFTWARE` registry file in `backup\`
before it adds the start entry. It changes no file of the game.

**Undo.** Delete the files in the table above from the drive, and delete the
value `cabstart` under `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Run`
in the cab's `SOFTWARE` registry file.

## Use

- Plug the dongle in **before** you power on the cab. `cabstart.bat` looks for
  the dongle only in the first 2 minutes after start.
- With the dongle plugged in, the game plays on the headset only. The cab
  speakers and the wired headphone socket are silent.
- With the dongle out, nothing changes: the cab plays on its own sound chip.

## The rule: no sound test at cab start

Never play a sound, and never open the headset's sound device, before the game
starts. In the tests, a program that played beeps at start made the game silent
on all outputs. The game's own log showed no error in that state. The likely
reason is the speaker mode that the test program set on the device; that
reason is not proven. `cabstart.bat` sets registry values, and nothing else.

## A different headset or USB sound device

1. Plug it in and start the cab. Run `cabdiag.bat` through the remote tool;
   its header shows the commands.
2. In `usb.txt`, find the device's ID (`Vid_xxxx&Pid_xxxx`) and its functions (`MI_xx`).
3. In `setupapi.log`, find each function for which Windows found no setup
   file. If you do not need the function, add a line for it in `cabnodriver.inf`
4. Find the device's name with `cabaudio2.exe` from [`../soundtest`](../soundtest/),
   with the game stopped. The name comes from the device, not from the setup
   file. For the INZONE dongle it is `INZONE H9 / INZONE H7 - Game`
5. In `cabstart.bat`, change the ID in the `reg query` line and in the `:mark`
   part, and change the `Playback` name. The name must be equal letter for letter.

## How the game uses sound

Found in the game's files `libbmsd.dll`, `libbmsd2.dll`, and
`libbmsd-engine.dll`, and in the game's log:

- The game opens the **default** DirectSound device, in the **exclusive** mode
  (write to the primary buffer), with **4 channels**, 16 bits.
- While the game runs, no other program can play a sound, and no program can
  record what the game plays.
- At its start, the game sets the Windows volume on the default device's
  "speakers" line. The headset has a "headphones" line, so that call fails
  (`W:bmsd2: win_volume_set() failed...`). The game ignores the failure.
- A device with 2 channels gets the front pair of the 4 channels. In a test,
  a tone on the rear pair did not reach the headset.

## How Windows XP picks the default device

- The default is a **name** in the registry of the cab user:
  `HKCU\Software\Microsoft\Multimedia\Sound Mapper`, value `Playback`
- If no device has that name, Windows uses another device and reports no error.
- The USB sound driver takes the device's name from the device. The name in
  `cabusbaudio.inf` shows only in the Windows device list.
- The device with the default role is always device number 0 for programs.
