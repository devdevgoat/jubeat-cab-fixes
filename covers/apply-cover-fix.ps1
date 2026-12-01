# apply-cover-fix.ps1 - give the 49 extra songs (11000001 to 11000051) their covers and titles.
#
# Run on the server PC after ..\drive\drive-online.ps1:
#   powershell -File apply-cover-fix.ps1
#
# Cause of the fault: the pictures of the extra songs are in a sheet from
# jubeat Ave. (tex_l44av_bnr_j_11_001.bin). The festo program loads only the
# sheets that it knows by name, and that sheet is not one of them.
# Fix: copy the 147 pictures into the spare sheet tex_l44fo_bnr_j_99_999.bin,
# which festo does load. The tool is jbsheet.py in this folder.
# Undo: copy tex_l44fo_bnr_j_99_999.orig.bin over tex_l44fo_bnr_j_99_999.bin.
# The script is safe to run again: it always merges from the .orig.bin backup.
param([UInt64]$Size = 64023257088)

$jbsheet = Join-Path $PSScriptRoot 'jbsheet.py'
$disk = @(Get-Disk | Where-Object Size -eq $Size)
if ($disk.Count -ne 1) { "Found $($disk.Count) disks with size $Size."; exit 1 }
$game = (Get-Partition -DiskNumber $disk[0].Number | Where-Object PartitionNumber -eq 3).DriveLetter
if (-not $game) { "The game partition has no drive letter. Run ..\drive\drive-online.ps1 first."; exit 1 }
$model = "${game}:\L44\J\mstrpro\contents\data\d3\model"
$sheet = "$model\tex_l44fo_bnr_j_99_999.bin"
$orig  = "$model\tex_l44fo_bnr_j_99_999.orig.bin"
$ave   = "$model\tex_l44av_bnr_j_11_001.bin"
if (-not (Test-Path $sheet) -or -not (Test-Path $ave)) { "A sheet file is absent in $model"; exit 1 }
if (-not (Test-Path $orig)) { Copy-Item $sheet $orig }
python $jbsheet check $orig $ave
python $jbsheet merge $orig $ave $sheet
python $jbsheet check $sheet
"pictures in the sheet now: " + (python $jbsheet list $sheet | Measure-Object).Count + " (expected: 150)"
