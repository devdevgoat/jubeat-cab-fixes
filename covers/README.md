# Covers of the extra songs

## Symptom

The 49 extra songs (numbers 11000001 to 11000051, which come from jubeat Ave.)
show a blank tile and no title in song select. The songs play correctly.

## Cause

For each song, the game asks for 4 pictures:

| Picture | Name in the game log | Where it is |
|---|---|---|
| Small cover (list tile) | `BNR_ID<number>` | A shared sheet file |
| Title | `IDX_ID<number>` | A shared sheet file |
| Small title | `IDX_MINI_ID<number>` | A shared sheet file |
| Big cover | `BNR_BIG_ID<number>` | Its own file, plus an entry in `d3\package\alldata.bin` |

The shared sheets are files in `data\d3\model` with names such as
`tex_l44fo_bnr_j_NN_NNN.bin`. The pictures of the extra songs are in the sheet
`tex_l44av_bnr_j_11_001.bin`: 147 pictures, 3 for each of the 49 songs. That
sheet is on the drive, but the festo program loads only the sheets that it
knows by name, and all of those start with `L44FO`.

The game log shows the fault as `W:aep: texname error [BNR_ID11000025]`.

## Fix

Copy the 147 pictures into the spare sheet `tex_l44fo_bnr_j_99_999.bin`, which
festo does load. The spare sheet has 3 pictures before the fix and 150 after.

1. Bring the drive online: [../drive/README.md](../drive/README.md)
2. Run:

   ```
   powershell -ExecutionPolicy Bypass -File apply-cover-fix.ps1
   ```

   The last line must say `pictures in the sheet now: 150 (expected: 150)`
3. Make the drive safe to pull.

**Undo.** In `data\d3\model` on the game partition, copy
`tex_l44fo_bnr_j_99_999.orig.bin` over `tex_l44fo_bnr_j_99_999.bin`

## What does not work

Both were tested on a PC copy of the game:

- To add only the big cover files of the extra songs.
- To add the Ave. sheet and its package list entry.

## The tool: jbsheet.py

`jbsheet.py` reads, lists, checks, and merges picture sheet files. It needs
Python 3 and no other package. It moves the packed pictures and does not
change them.

```
python jbsheet.py list  SHEET              show the picture names in a sheet
python jbsheet.py check SHEET [SHEET ...]  read each sheet, write it to memory, compare with the file
python jbsheet.py merge BASE ADD OUT       OUT = pictures of BASE + the pictures of ADD that BASE lacks
```

`check` printed `same` for 1,914 of 1,916 sheets of one game build. The 2
others are empty sheets. The file format is in the header of `jbsheet.py`.
