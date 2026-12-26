# SPDX-License-Identifier: GPL-3.0-or-later
"""Strict SourcePawn 1.12 section comparison for local, trusted builds."""
from hashlib import sha256
import re
import struct
import zlib


def require(ok, why):
    if not ok:
        raise ValueError(why)


def digest(data):
    return sha256(data).hexdigest()


def parse(raw):
    require(len(raw) >= 24, "short SMX")
    magic, version, mode, disk, size, count, strings, base = struct.unpack_from("<4sHB IIBII", raw)
    require(magic == b"FFPS" and version == 0x102 and mode in (0, 1), "unsupported SMX")
    require(disk == len(raw) and strings == 24+12*count and strings < base < len(raw)
            and base < size <= 64*1024**2, "invalid size/table")
    tail = raw[base:]
    if mode:
        decoder = zlib.decompressobj()
        tail = decoder.decompress(tail, size-base+1)
        require(decoder.eof and not decoder.unused_data, "invalid compressed payload")
    require(len(tail) == size-base, "bad image size")
    sections = {}
    cursor = base
    next_name = strings
    for i in range(count):
        name_at, pos, length = struct.unpack_from("<III", raw, 24+12*i)
        end = raw.find(b"\0", strings+name_at, base)
        require(end > strings+name_at == next_name, "bad name")
        next_name = end+1
        key = raw[strings+name_at:end].decode("ascii")
        require(key not in sections and pos == cursor and pos+length <= size, "duplicate or invalid section")
        sections[key] = tail[pos-base:pos-base+length]
        cursor += length
    required = {".code", ".data", ".publics", ".pubvars", ".natives", ".names", "rtti.data", "rtti.methods"}
    require(next_name == base, "extra section metadata")
    require(cursor == size and required <= sections.keys() and all(sections[k] for k in required), "missing section")
    return sections


def normalized(sections):
    # PlVers in core.inc contains API, compiler string, date and time pointers.
    # Change only the two fixed-width strings referenced by __version.
    data = bytearray(sections[".data"])
    names = sections[".names"]
    variables = sections[".pubvars"]
    require(len(variables) % 8 == 0, "bad pubvars")
    offsets = [addr for addr, key in struct.iter_unpack("<II", variables)
               if names[key:key+10] == b"__version\0"]
    require(len(offsets) == 1, "missing __version")
    length, _, base = struct.unpack_from("<III", data)
    require(base == 12 and base+length <= len(data) and offsets[0]+16 <= length, "bad data layout")
    _, compiler, date, time = struct.unpack_from("<IIII", data, base+offsets[0])
    layout = (date, time, offsets[0])
    require(compiler == 0 and (
        (layout == (12, 24, 36) and data[base:base+12] in (b"1.12.0.7260\0", b"1.12.0.7220\0")) or
        (layout == (16, 28, 40) and data[base:base+14] == b"1.12.0-manual\0")
    ), "unexpected PlVers layout")
    for offset, pattern, width in [(date, rb"\d\d/\d\d/\d{4}", 10), (time, rb"[0-9]{2}:[0-9]{2}:[0-9]{2}", 8)]:
        start = base+offset
        require(re.fullmatch(pattern+b"\0", data[start:start+width+1]), "invalid build stamp")
        data[start:start+width] = bytes(width)
    return {**sections, ".data": bytes(data)}


def hashes(raw):
    return {key: digest(value) for key, value in normalized(parse(raw)).items()}


def myinfo(sections):
    names = sections[".names"]
    data = sections[".data"]
    size, _, base = struct.unpack_from("<III", data)
    require(base == 12 and size+base == len(data), "invalid data segment")
    data = data[base:]

    def string(buf, addr):
        return buf[addr:buf.index(b"\0", addr)].decode("utf8")

    locations = [addr for addr, key in struct.iter_unpack("<II", sections[".pubvars"])
                 if string(names, key) == "myinfo"]
    require(len(locations) == 1, "missing or duplicate myinfo")
    pointers = struct.unpack_from("<5I", data, locations[0])
    return dict(zip(("name", "description", "author", "version", "url"), (string(data, i) for i in pointers)))
