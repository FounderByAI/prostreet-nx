"""Stage Russian in-game text for a clean ProStreet USA + TU2 install."""

import argparse
import hashlib
from pathlib import Path
import struct

# The base disc and TU2 each have a separate resource index.
INDEXES = {
    "game_root/NFS/ZDIR.BIN": "12467a79bdf46ee0bbfe8b17e43192a9b04f0ec001e7e3de87f57195dfb16054",
    "tu/ZDIR.BIN": "7dc04dc3ee9d4de4538e27fbcbaffcbda52fec8dab37e644865a10ffbe5b8a06",
}
GLOBAL = "b3e062eaa0ecb0a744d145938eff5750a9a8a213e9cb314068bc5f6f2b02e624"
TEXT = {0x474798C2: 0x90B8293D, 0xA2F278D3: 0x587EAE8E, 0x0076D553: 0xB6030B0E}
RECORD = struct.Struct("<6I")


def verify(file, expected):
    digest = hashlib.sha256()
    with file.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != expected:
        raise ValueError(f"{file} differs from USA + TU2. Use a clean copy of the install.")


def redirect(data):
    offsets = {rec[0]: i * RECORD.size for i, rec in enumerate(RECORD.iter_unpack(data))}
    result = bytearray(data)
    for english, russian in TEXT.items():
        dest, src = offsets[english], offsets[russian]
        # Keep the lookup key. Both records point into the same 00GLOBAL.BIN.
        result[dest + 4:dest + RECORD.size] = data[src + 4:src + RECORD.size]
    return result


def stage(root, output):
    verify(root / "game_root/NFS/00GLOBAL.BIN", GLOBAL)
    indexes = {}
    for name, digest in INDEXES.items():
        verify(root / name, digest)
        indexes[name] = redirect((root / name).read_bytes())
    # Never edit the original install or merge with an existing output.
    output.mkdir()
    for name, data in indexes.items():
        file = output / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("install", type=Path, help="Local copy of switch/prostreet-nx")
    parser.add_argument("output", type=Path, help="New folder for the two indexes")
    args = parser.parse_args()
    try:
        stage(args.install, args.output)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print("Both indexes ready. Keep your originals and select English for Russian text.")
