# drive-online.ps1 - bring a cab drive in the USB bay online on the server PC.
#
#   powershell -File drive-online.ps1                 the 60 GB test drive, for write
#   powershell -File drive-online.ps1 -ReadOnly       the same, read only
#   powershell -File drive-online.ps1 -Size 40020664320 -ReadOnly    the 40 GB cab drive
#
# The drive is found by its size in bytes, because Windows changes disk numbers.
# RULE: the 40 GB drive is the working original. Always use -ReadOnly for it.
# If the script says "not found" right after you switch the bay on, wait 10
# seconds and run it again: the bay needs time to show the drive.
param([UInt64]$Size = 64023257088, [switch]$ReadOnly)

$disk = @(Get-Disk | Where-Object Size -eq $Size)
if ($disk.Count -ne 1) {
  "Found $($disk.Count) disks with size $Size. Disks now:"
  Get-Disk | Select-Object Number, FriendlyName, Size, IsOffline | Format-Table -AutoSize
  exit 1
}
Set-Disk -Number $disk[0].Number -IsReadOnly ([bool]$ReadOnly)
Set-Disk -Number $disk[0].Number -IsOffline $false
Start-Sleep 5
# Partition 1 = Windows (C: on the cab), partition 3 = game (D: on the cab).
Get-Partition -DiskNumber $disk[0].Number | Select-Object DiskNumber, PartitionNumber, DriveLetter, Size | Format-Table -AutoSize
