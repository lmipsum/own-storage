# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes a module's only segment read-only and executable, as the PS3 loads no writable and
executable one; prx-gen writes one segment with all three rights. A module whose code keeps a
writable global or static would fault on its first write, so one with any writable section the
loader alone does not write is refused, as is one without a symbol table to tell.

Usage: read_only_segment.py <module.prx> <output.prx>
"""

import struct
import sys

PT_LOAD = 1
# Read and execute, for the ELF and for the PPU, as the system's own modules mark their code.
READ_EXECUTE = 0x400005
# The ELF flags the system's own modules carry.
MODULE_FLAGS = 0x1000000
SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHT_NOBITS = 8
SHF_WRITE = 1
STT_OBJECT = 1
# Writable sections only the system's loader writes, as it links and relocates the module, before
# the module runs: the imports' stub table and function stubs it fills in (.lib.stub,
# .data.sceFStub and .data.sceFStub.<library>), the function descriptors (.opd) and the TOC (.got)
# it relocates. The module's own code never stores to them.
LOADER_SECTIONS = {b".lib.stub", b".data.sceFStub", b".opd", b".got"}
LOADER_PREFIXES = (b".data.sceFStub.",)
# The SDK's own, which the module never writes: its version word, read by the system.
ALLOWED_OBJECTS = {b"sys_prx_version_vslot"}
# The one section allowed to hold the allowed objects.
DATA_SECTION = b".data"
# lv2-prx.ld ends .bss with ALIGN(8): that many bytes, no object's, may be there.
BSS_SECTION = b".bss"
BSS_PADDING = 8


class ModuleError(Exception):
    """Why a module is refused."""


def writable_problems(module: bytes) -> list:
    """What the module keeps writable beyond what the loader alone writes; empty when nothing."""
    (shoff,) = struct.unpack_from(">Q", module, 40)
    (shentsize, shnum, shstrndx) = struct.unpack_from(">HHH", module, 58)
    sections = [
        struct.unpack_from(">IIQQQQIIQQ", module, shoff + i * shentsize) for i in range(shnum)
    ]

    def name(table: int, offset: int) -> bytes:
        start = sections[table][4] + offset
        return module[start:module.index(bytes(1), start)]

    symbol_tables = [section for section in sections if section[1] == SHT_SYMTAB]
    if not symbol_tables:
        raise ModuleError("no symbol table: what is writable cannot be told")
    # Each section's object bytes, by the objects' names.
    objects = {}
    for section in symbol_tables:
        offset, size, link, entry_size = section[4], section[5], section[6], section[9]
        for at in range(offset, offset + size, entry_size):
            st_name, st_info, _, st_shndx, _, st_size = struct.unpack_from(">IBBHQQ", module, at)
            if st_info & 0xF == STT_OBJECT and 0 < st_shndx < shnum:
                objects.setdefault(st_shndx, []).append((name(link, st_name), st_size))
    problems = []
    for index, section in enumerate(sections):
        section_name = name(shstrndx, section[0])
        kind, flags, size = section[1], section[2], section[5]
        if not flags & SHF_WRITE or kind not in (SHT_PROGBITS, SHT_NOBITS) or size == 0:
            continue
        if section_name in LOADER_SECTIONS or section_name.startswith(LOADER_PREFIXES):
            continue
        held = objects.get(index, [])
        own = [symbol for symbol, _ in held if symbol not in ALLOWED_OBJECTS]
        allowed_bytes = sum(object_size for symbol, object_size in held
                            if symbol in ALLOWED_OBJECTS)
        label = section_name.decode("ascii", "replace")
        if own:
            problems.append(label + ": " + ", ".join(
                sorted(symbol.decode("ascii", "replace") for symbol in own)))
        elif section_name == DATA_SECTION and size == allowed_bytes:
            continue
        elif section_name == BSS_SECTION and not held and size < BSS_PADDING:
            continue
        else:
            problems.append("%s: %d bytes of no allowed object" % (label, size))
    return problems


def read_only(module: bytes) -> bytes:
    """The module with its first program header read-only; it must be its one loadable segment."""
    elf = bytearray(module)
    if elf[:4] != b"\x7fELF" or elf[4] != 2 or elf[5] != 2:
        raise ValueError("not a big-endian 64-bit ELF")
    (phoff,) = struct.unpack_from(">Q", elf, 32)
    (phnum,) = struct.unpack_from(">H", elf, 56)
    loads = [i for i in range(phnum) if struct.unpack_from(">I", elf, phoff + i * 56)[0] == PT_LOAD]
    if loads != [0]:
        raise ValueError("expected one loadable segment, first among the program headers")
    struct.pack_into(">I", elf, 48, MODULE_FLAGS)
    struct.pack_into(">I", elf, phoff + 4, READ_EXECUTE)
    return bytes(elf)


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[-1], file=sys.stderr)
        return 2
    with open(sys.argv[1], "rb") as source:
        module = source.read()
    try:
        problems = writable_problems(module)
    except ModuleError as error:
        print("module refused: " + str(error), file=sys.stderr)
        return 1
    if problems:
        print("writable in a read-only module: " + "; ".join(problems), file=sys.stderr)
        return 1
    with open(sys.argv[2], "wb") as target:
        target.write(read_only(module))
    return 0


if __name__ == "__main__":
    sys.exit(main())
