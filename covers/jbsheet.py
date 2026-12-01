"""jbsheet.py - read, list, and merge jubeat picture sheet files.

A picture sheet is a file such as tex_l44fo_bnr_j_99_999.bin in the game folder
data\\d3\\model. One sheet holds many small pictures (song covers and song titles).
Each picture has a name, for example BNR_ID11000025.

Why this tool exists: jubeat festo loads only the sheets that it knows by name.
The 49 extra songs have their pictures in a sheet from jubeat Ave., and festo
does not load that sheet. This tool copies those pictures into a sheet that
festo does load.

Commands:
    python jbsheet.py list  SHEET
        Show the picture names in SHEET.
    python jbsheet.py check SHEET [SHEET ...]
        Read each sheet, write it to memory, and compare with the file.
        "same" means that this tool writes the format correctly.
        (The 1 to 3 unused fill bytes after a picture are not compared.)
    python jbsheet.py merge BASE ADD OUT
        Write OUT = all pictures of BASE, then the pictures of ADD that BASE
        does not have. BASE and ADD do not change.

The pictures stay packed. This tool moves them and does not change them.

File layout (all numbers little-endian, found by a survey of 1,915 sheets):
    0x00  "PXET", then 2 fixed numbers
    0x0C  size of the file
    0x10  1
    0x14  number of pictures
    0x1C  where the picture data starts
    0x34  where the name list starts (always 0x40)
    0x3C  where the picture table starts
    name list ("PMAN"): for each picture a hash of its name, its position,
        and where its name text is. The entries are in hash order.
    picture table: for each picture 0, the size of its data, and where it is.
    picture data: each picture starts on a multiple of 4 bytes.
"""
import struct
import sys

HEADER_SIZE = 0x40      # The name list always starts here.
NAME_ENTRIES_AT = 0x1C  # Where the entries start, counted from the start of the name list.


def name_hash(name):
    """Return the 32-bit hash that the game uses to find a picture by name."""
    value = 0
    for char in name:
        for bit in range(6):  # The game uses only the low 6 bits of each character.
            value = (((value >> 31) * 0x4C11DB7) ^ ((value << 1) | ((char >> bit) & 1))) & 0xFFFFFFFF
    return value


def read_sheet(path):
    """Return the pictures of a sheet as a list of (name, packed data), in file order."""
    with open(path, "rb") as file:
        data = file.read()
    if data[:4] != b"PXET":
        raise ValueError(path + " is not a picture sheet (no PXET at the start)")
    count = struct.unpack_from("<I", data, 0x14)[0]
    names_at = struct.unpack_from("<I", data, 0x34)[0]
    table_at = struct.unpack_from("<I", data, 0x3C)[0]
    entries_at = names_at + struct.unpack_from("<I", data, names_at + 0x18)[0]

    names = [None] * count
    for i in range(count):
        _hash, position, text_at = struct.unpack_from("<III", data, entries_at + 12 * i)
        start = names_at + text_at
        names[position] = data[start:data.index(b"\0", start)]

    pictures = []
    for i in range(count):
        _zero, size, start = struct.unpack_from("<III", data, table_at + 12 * i)
        pictures.append((names[i], data[start:start + size]))
    return pictures


def build_sheet(pictures):
    """Return the bytes of a sheet file that holds the given (name, packed data) list."""
    count = len(pictures)

    # Name texts, one after the other, each with a 0 byte at its end.
    texts_at = NAME_ENTRIES_AT + 12 * count
    texts = b""
    text_places = []
    for name, _data in pictures:
        text_places.append(texts_at + len(texts))
        texts += name + b"\0"
    while (texts_at + len(texts)) % 4:  # The name list ends on a multiple of 4 bytes.
        texts += b"\0"

    # Name entries, in hash order, so that the game can search them fast.
    entries = sorted((name_hash(name), i, text_places[i]) for i, (name, _data) in enumerate(pictures))
    # Two search numbers that depend only on the number of pictures:
    # half = the largest power of 2 that is not more than count / 2.
    half = 0 if count < 2 else 1 << ((count // 2).bit_length() - 1)
    mask = 0 if count < 2 else 2 * half - 1
    name_list = struct.pack("<4sIIIIHHI", b"PMAN", texts_at + len(texts), 0x30000, 0x10000,
                            count, half, mask, NAME_ENTRIES_AT)
    name_list += b"".join(struct.pack("<III", *entry) for entry in entries) + texts

    # Picture table, then the picture data.
    table_at = HEADER_SIZE + len(name_list)
    data_at = table_at + 12 * count
    table = b""
    body = b""
    for _name, data in pictures:
        table += struct.pack("<III", 0, len(data), data_at + len(body))
        body += data + b"\0" * (-len(data) % 4)

    size = data_at + len(body)
    header = struct.pack("<4sIIIII", b"PXET", 0x10000, 0x10100, size, 1, count)
    header += struct.pack("<II", 0, data_at) + b"\0" * 20 + struct.pack("<III", HEADER_SIZE, 0, table_at)
    return header + name_list + table + body


def same_as_file(path):
    """Return True if this tool writes the sheet at path back with the same bytes.

    The 1 to 3 fill bytes after a picture are not compared: the game does not
    read them, and some original files have old data there.
    """
    with open(path, "rb") as file:
        original = bytearray(file.read())
    pictures = read_sheet(path)
    built = bytearray(build_sheet(pictures))
    if len(original) != len(built):
        return False
    table_at = struct.unpack_from("<I", built, 0x3C)[0]
    for i, (_name, data) in enumerate(pictures):
        _zero, size, start = struct.unpack_from("<III", built, table_at + 12 * i)
        fill = -size % 4
        original[start + size:start + size + fill] = b"\0" * fill
    return original == built


def merge(base_path, add_path, out_path):
    """Write out_path with the pictures of the base sheet plus the new pictures of the add sheet."""
    pictures = read_sheet(base_path)
    have = {name for name, _data in pictures}
    added = [(name, data) for name, data in read_sheet(add_path) if name not in have]
    with open(out_path, "wb") as file:
        file.write(build_sheet(pictures + added))
    print("%s: %d pictures from %s + %d new pictures from %s" %
          (out_path, len(pictures), base_path, len(added), add_path))


def main(args):
    if len(args) >= 2 and args[0] == "list":
        for name, data in read_sheet(args[1]):
            print("%-28s %8d bytes" % (name.decode(), len(data)))
    elif len(args) >= 2 and args[0] == "check":
        for path in args[1:]:
            print("same" if same_as_file(path) else "DIFFERENT", path)
    elif len(args) == 4 and args[0] == "merge":
        merge(args[1], args[2], args[3])
    else:
        print(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
