# apply-headset-fix.ps1 - make the cab's Windows XP accept the Sony INZONE H9 / H7
# USB headset dongle. It also installs the remote command tool (optional).
#
# Run on the server PC after ..\drive\drive-online.ps1:
#   powershell -File apply-headset-fix.ps1                  with the remote command tool
#   powershell -File apply-headset-fix.ps1 -NoRemoteTool    without it
# Then run ..\drive\drive-offline.ps1.
#
# What it puts on the drive (see README.md in this folder for the reasons):
#   Windows partition (C: on the cab)
#     WINDOWS\system32\drivers\usbaudio.sys   Microsoft's USB sound driver (not in git; see README)
#     WINDOWS\inf\cabusbaudio.inf             setup file for USB sound devices
#     WINDOWS\inf\cabnodriver.inf             marks the dongle's serial port as "no driver needed"
#     WINDOWS\cabstart.bat                    makes the headset the default device at each start
#     WINDOWS\cabsh.exe                       remote command tool (optional)
#     registry, SOFTWARE file: Run entry "cabstart"
#   Game partition (D: on the cab)
#     cabfix\remote-on.txt                    switch file: the remote tool starts only if it is there
#
# The script is safe to run again. It changes no file of the game.
# Undo: delete the files above and the Run entry "cabstart".
param([UInt64]$Size = 64023257088, [switch]$NoRemoteTool)

$root = Split-Path $PSScriptRoot -Parent
$driver = Join-Path $PSScriptRoot 'driver\usbaudio.sys'
$tool = Join-Path $root 'remote\cabsh.exe'
if (-not (Test-Path $driver)) { "Missing $driver. See 'Where the driver comes from' in README.md."; exit 1 }
if (-not $NoRemoteTool -and -not (Test-Path $tool)) { "Missing $tool. Run ..\remote\build.bat first, or use -NoRemoteTool."; exit 1 }

$disk = @(Get-Disk | Where-Object Size -eq $Size)
if ($disk.Count -ne 1) { "Found $($disk.Count) disks with size $Size."; exit 1 }
$parts = Get-Partition -DiskNumber $disk[0].Number
$win  = ($parts | Where-Object PartitionNumber -eq 1).DriveLetter
$game = ($parts | Where-Object PartitionNumber -eq 3).DriveLetter
if (-not $win -or -not $game) { "A partition has no drive letter. Run ..\drive\drive-online.ps1 first."; exit 1 }
if (-not (Test-Path "${win}:\WINDOWS\system32\config\SOFTWARE")) { "Partition 1 is not the cab's Windows partition."; exit 1 }

# 1. Driver, setup files, start script.
Copy-Item $driver "${win}:\WINDOWS\system32\drivers\usbaudio.sys" -Force
Copy-Item (Join-Path $PSScriptRoot 'cabusbaudio.inf') "${win}:\WINDOWS\inf\cabusbaudio.inf" -Force
Copy-Item (Join-Path $PSScriptRoot 'cabnodriver.inf') "${win}:\WINDOWS\inf\cabnodriver.inf" -Force
Copy-Item (Join-Path $PSScriptRoot 'cabstart.bat')    "${win}:\WINDOWS\cabstart.bat" -Force

# 2. Remote command tool and its switch file.
if ($NoRemoteTool) {
  Remove-Item "${win}:\WINDOWS\cabsh.exe", "${game}:\cabfix\remote-on.txt" -Force -ErrorAction SilentlyContinue
} else {
  Copy-Item $tool "${win}:\WINDOWS\cabsh.exe" -Force
  New-Item -ItemType Directory -Force "${game}:\cabfix" | Out-Null
  Set-Content "${game}:\cabfix\remote-on.txt" "Delete this file to stop the remote command tool cabsh.exe at the next start."
}

# 3. Start entry in the cab's registry: "cabstart" in. An entry "cablog" from early tests goes out.
$backup = Join-Path $root 'backup'
New-Item -ItemType Directory -Force $backup | Out-Null
$hive = "${win}:\WINDOWS\system32\config\SOFTWARE"
Copy-Item $hive (Join-Path $backup ("SOFTWARE.before-" + (Get-Date -Format 'yyyy-MM-dd-HHmm'))) -Force
reg load HKLM\CABFIX $hive | Out-Null
reg delete 'HKLM\CABFIX\Microsoft\Windows\CurrentVersion\Run' /v cablog /f 2>$null | Out-Null
reg add 'HKLM\CABFIX\Microsoft\Windows\CurrentVersion\Run' /v cabstart /t REG_SZ /d 'cmd.exe /c start /min C:\WINDOWS\cabstart.bat' /f | Out-Null
reg query 'HKLM\CABFIX\Microsoft\Windows\CurrentVersion\Run'
[gc]::Collect(); Start-Sleep 2
reg unload HKLM\CABFIX | Out-Null

# 4. Remove the files of early tests, if they are there.
$old = @("${win}:\WINDOWS\cablog.bat", "${win}:\WINDOWS\cabaudio.exe", "${win}:\WINDOWS\cabaudio2.exe",
         "${win}:\WINDOWS\cabps.exe", "${win}:\WINDOWS\cabtest.wav",
         "${win}:\WINDOWS\system32\config\SOFTWARE.cabfix-backup",
         "${win}:\Documents and Settings\Administrator\NTUSER.DAT.cabfix-backup")
foreach ($p in $parts | Where-Object DriveLetter) { $old += "$($p.DriveLetter):\cablog-*"; $old += "$($p.DriveLetter):\cabfix-backup" }
foreach ($item in $old) { Remove-Item $item -Recurse -Force -ErrorAction SilentlyContinue }

# 5. Show the result.
"On the drive now:"
Get-Item "${win}:\WINDOWS\system32\drivers\usbaudio.sys", "${win}:\WINDOWS\inf\cab*.inf", "${win}:\WINDOWS\cab*.*", "${game}:\cabfix\*" -ErrorAction SilentlyContinue |
  ForEach-Object { "  {0}  {1} bytes" -f $_.FullName, $_.Length }
"Next: powershell -File ..\drive\drive-offline.ps1 < NUL"
