# Work on the cab's drive in a USB bay

Each fix that must stay after power off goes on the drive while it is in a
USB bay on the server PC. These 2 scripts bring the drive online and make it
safe to pull.

## Steps

1. Power off the cab. Put the drive in the bay. Switch the bay on.
2. Bring the drive online:

   ```
   powershell -ExecutionPolicy Bypass -File drive-online.ps1
   ```

   The script prints the drive letters. Partition 1 is Windows (`C:` on the
   cab), partition 3 is the game (`D:` on the cab). If the script says "not
   found", wait 10 seconds and run it again: the bay needs time.
3. Run the fix scripts.
4. Make the drive safe to pull:

   ```
   powershell -ExecutionPolicy Bypass -File drive-offline.ps1 < NUL
   ```

   Each partition must show `is NOT Dirty`, and the drive must show `IsOffline True`

## Options

| Option | Meaning |
|---|---|
| `-Size <bytes>` | Size of the drive. The scripts find the drive by its size, because Windows changes disk numbers. To see the size: `Get-Disk` in PowerShell. |
| `-ReadOnly` | `drive-online.ps1` only: no program can write to the drive. |

## Rules

- **Keep one drive as the working original.** Bring it online only with
  `-ReadOnly`, and make all changes on a copy.
- **Do not pull a drive that is online.**
- **Always run `drive-offline.ps1`.** It repairs the "needs a check" mark of a
  partition. The cab runs a long disk check at start if a partition has that mark.
- **Keep `< NUL` in the offline command.** Without it, the disk check can wait
  for an answer for ever, when a program still has a file open on the drive.
