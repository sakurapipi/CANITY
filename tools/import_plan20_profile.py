"""Copy a completed v2.5.0 Windows profile to a fresh candidate data directory.
Usage: py tools/import_plan20_profile.py LEGACY_SAV EMPTY_CANDIDATE_DIR
No source file is ever opened for writing; no in-flight rules are emulated.
The candidate EXE verifies the input again and migrates on first open.
"""
import argparse
import os
from pathlib import Path
import struct
import sys
import tempfile

MAX_BYTES = 16 * 1024 * 1024
V46_BYTES = 18576
def inspect_v46(data):
    if not 8 <= len(data) <= MAX_BYTES:
        raise ValueError("Invalid file length.")
    if data[:4] == b"CSAV":
        if len(data) < 32:
            raise ValueError("Truncated envelope.")
        _, version, _, checksum, length = struct.unpack_from("<5I", data)
        payload = data[20:]
        h = 2166136261
        for byte in payload:
            h = ((h ^ byte) * 16777619) & 0xffffffff
        if version != 1 or length != len(payload) or h != checksum:
            raise ValueError("Invalid envelope.")
        layout, count, _ = struct.unpack_from("<III", payload)
        offset = 12 + 8 * count
        if layout != 1 or count < 1 or count > 64 or offset > length:
            raise ValueError("Invalid chunk table.")
        blob, seen = None, set()
        for i in range(count):
            tag, schema, size = struct.unpack_from("<HHI", payload, 12 + 8*i)
            if tag in seen or offset + size > length:
                raise ValueError("Invalid chunk.")
            seen.add(tag)
            if tag == 255:
                if schema != 1: raise ValueError("Unsupported profile schema.")
                blob = payload[offset:offset+size]
            offset += size
        if offset != length or blob is None: raise ValueError("Missing profile.")
    else:
        blob = data
    if len(blob) != V46_BYTES or struct.unpack_from("<II", blob) != (0x43414E32,46):
        raise ValueError("Expected a Windows v2.5.0 / v46 profile.")
    if struct.unpack_from("<i",blob,76)[0] != 0:
        raise ValueError("An in-flight run belongs to the original v2.5.0 EXE. Finish it there first.")
    slot = struct.unpack_from("<i",blob,11744)[0]
    if not 0 <= slot < 3: raise ValueError("Invalid slot.")
    return slot

def validate_native_save_directory(dest):
    # The Windows game reads CANITY_DATA_DIR and saves through ANSI Win32 APIs.
    # Python can create a valid copy in a directory the game cannot name.
    # Reject both unencodable characters and best-fit aliases before mkdir.
    if os.name == "nt":
        name=str(dest)
        try: readable=name.encode("mbcs", "strict").decode("mbcs", "strict")==name
        except UnicodeError: readable=False
        if not readable:
            raise ValueError("The game cannot read this folder with the current Windows code page. Choose a supported path, for example a simple ASCII path.")

        # SavePathForSlot and the backup reader use fixed MAX_PATH-byte buffers;
        # Win32 must also be able to create the mandatory v46 recovery snapshot.
        # Check both limits: a DBCS path can fit in UTF-16 but overflow the C buffer.
        base = str(dest / "canity-p20-2.sav")
        if (len((base + ".bak").encode("mbcs")) >= 260 or
                len((base + ".v46.bak").encode("utf-16-le")) // 2 >= 260):
            raise ValueError("The folder path is too long for native Windows saves and backups. Choose a shorter path.")

def copy_profile(source, dest):
    source,dest = Path(source).resolve(strict=True),Path(dest).resolve()
    validate_native_save_directory(dest)
    if dest == source.parent: raise ValueError("Choose a separate empty candidate data directory.")
    with source.open("rb") as handle: data = handle.read(MAX_BYTES+1)
    slot = inspect_v46(data)
    dest.mkdir(parents=True,exist_ok=True)
    if any(dest.iterdir()):raise ValueError("Candidate directory must be empty; nothing overwritten.")
    target = dest / ("canity-p20-%d.sav" % slot)
    # Atomic, no-clobber link on NTFS. Unsupported filesystem fails safely.
    # Keep the staging suffix shorter than the longest native save suffix so
    # valid destinations are not rejected by the import tool's own staging path.
    with tempfile.NamedTemporaryFile(dir=dest,prefix=".p20-",delete=False) as f:
        stage = Path(f.name)
        try:
            f.write(data); f.flush(); os.fsync(f.fileno())
        except BaseException:
            f.close();stage.unlink(missing_ok=True);raise
    try:
        os.link(stage,target)
    finally:
        stage.unlink(missing_ok=True)
    return target
if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("legacy_sav");parser.add_argument("empty_candidate_dir")
    a=parser.parse_args()
    # A narrow redirected console must not report that an already committed copy failed.
    sys.stdout.reconfigure(errors="backslashreplace")
    try: print("Copied; use this folder for CANITY_DATA_DIR:",copy_profile(a.legacy_sav,a.empty_candidate_dir).parent)
    except (OSError,ValueError) as err: parser.exit(1,str(err)+"\n")
