# SPDX-License-Identifier: GPL-3.0-or-later
"""Check one authorized offline server module against an independent inventory.
Only the digest, basic ELF metadata and program headers are checked. Never load it.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import sys


MAX_SIZE = 256 * 1024 * 1024
# ELF class -> (machine, ELF header after e_ident, program header)
LAYOUT = {32: (3, "<HHIIIIIHHHHHH", "<IIIIIIII"),
          64: (62, "<HHIQQQIHHHHHH", "<IIQQQQQQ")}


class Rejected(Exception):
    pass


def require(condition, code):
    if not condition:
        raise Rejected(code)


def verify(raw, sha256, size, bits):
    require(0 < size <= MAX_SIZE and len(raw) == size, "size")
    require(re.fullmatch("[0-9a-fA-F]{64}", sha256), "digest_format")
    digest = hashlib.sha256(raw).hexdigest()
    require(digest == sha256.lower(), "digest")
    require(size >= 16 and raw[:4] == b"\x7fELF", "magic")
    require(bits in LAYOUT and raw[4] == (1 if bits == 32 else 2), "class")
    require(raw[5:7] == b"\x01\x01", "encoding_or_version")
    require(raw[7] in (0, 3) and raw[8] == 0, "abi")
    machine, header, program = LAYOUT[bits]
    ehsize = 16 + struct.calcsize(header)
    require(size >= ehsize, "short_header")
    kind, arch, version, _, table, _, _, hsize, stride, count, *_ = struct.unpack_from(header, raw, 16)
    require(kind == 3 and arch == machine and version == 1, "type_machine_version")
    require(hsize == ehsize and stride == struct.calcsize(program), "header_size")
    require(0 < count <= 1024 and table >= ehsize and table + count*stride <= size, "program_table")

    loads = []
    dynamic = None
    for i in range(count):
        row = struct.unpack_from(program, raw, table + i*stride)
        if bits == 32:
            tag, offset, addr, _, length, memory, flags, align = row
        else:
            tag, flags, offset, addr, _, length, memory, align = row
        require(tag != 3, "interpreter")  # PT_INTERP is outside this shared-module pilot
        if tag not in (1, 2):
            continue
        require(offset + length <= size and length <= memory and addr + memory <= 1 << bits, "segment_bounds")
        if tag == 1:
            require(align <= 1 or (align & (align-1) == 0 and (addr-offset) % align == 0), "alignment")
            loads.append((offset, addr, length, flags))
        else:
            require(dynamic is None and length >= bits//4 and length % (bits//4) == 0, "dynamic_size")
            dynamic = offset, addr, length
    require(any(length and flags & 1 for _, _, length, flags in loads), "no_executable_load")
    require(dynamic is not None, "no_dynamic")
    start, address, length = dynamic
    require(any(off <= start and start + length <= off + n and address-va == start-off
                for off, va, n, _ in loads), "dynamic_outside_load")
    return {"result": "inventory_match", "sha256": digest, "bytes": size, "bits": bits,
            "machine": "i386" if bits == 32 else "x86_64",
            "osabi": "SYSV" if raw[7] == 0 else "GNU", "load_segments": len(loads)}


def check_file(path, sha256, size, bits):
    require(0 < size <= MAX_SIZE, "size")
    require(re.fullmatch("[0-9a-fA-F]{64}", sha256), "digest_format")
    info = path.lstat()
    reparse = getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)
    require(stat.S_ISREG(info.st_mode) and not reparse, "regular_file_required")
    require(info.st_size == size, "size")
    with path.open("rb") as stream:
        before = os.fstat(stream.fileno())
        require(stat.S_ISREG(before.st_mode) and before.st_size == size, "size")
        raw = stream.read(size + 1)
        after = os.fstat(stream.fileno())
        require(before.st_mtime_ns == after.st_mtime_ns and after.st_size == size, "changed")
    return verify(raw, sha256, size, bits)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sample", type=Path)
    parser.add_argument("--sha256", required=True)
    parser.add_argument("--size", required=True, type=int)
    parser.add_argument("--bits", required=True, type=int, choices=LAYOUT)
    args = parser.parse_args(argv)
    try:
        report = check_file(args.sample, args.sha256, args.size, args.bits)
    except (Rejected, OSError) as exc:
        report = {"result": "rejected", "reason": str(exc) if isinstance(exc, Rejected) else "file_error"}
    report.update(runtime="unverified", linux_support="unverified")
    print(json.dumps(report, sort_keys=True))
    return int(report["result"] != "inventory_match")


if __name__ == "__main__":
    sys.exit(main())
