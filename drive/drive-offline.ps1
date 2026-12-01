# drive-offline.ps1 - make a cab drive safe to pull from the USB bay on the server PC.
#
#   powershell -File drive-offline.ps1 < NUL            the 60 GB test drive
#   powershell -File drive-offline.ps1 -Size 40020664320 < NUL
#
# What it does: writes all cached data, repairs each partition that has the
# "needs a check" mark, and sets the drive offline.
# Why the check: the cab runs its own long disk check at start if a partition
# has that mark.
# Why "< NUL" and "/x": without them, chkdsk can wait for an answer for ever
# when a program still has a file open on the drive (this occurred in tests).
param([UInt64]$Size = 64023257088)

$disk = @(Get-Disk | Where-Object Size -eq $Size)
if ($disk.Count -ne 1) { "Found $($disk.Count) disks with size $Size."; exit 1 }
$readOnly = $disk[0].IsReadOnly
foreach ($part in Get-Partition -DiskNumber $disk[0].Number | Where-Object DriveLetter) {
  $letter = $part.DriveLetter
  if (-not $readOnly) {
    Write-VolumeCache -DriveLetter $letter
    if ((fsutil dirty query "${letter}:") -match 'is Dirty') {
      (cmd /c "echo Y| chkdsk ${letter}: /f /x" | Select-String 'found no problems|errors|corrections|Cannot') | ForEach-Object { "${letter}: $_" }
    }
  }
  fsutil dirty query "${letter}:"
}
Set-Disk -Number $disk[0].Number -IsOffline $true
Get-Disk -Number $disk[0].Number | Select-Object Number, Size, IsOffline, IsReadOnly | Format-Table -AutoSize
