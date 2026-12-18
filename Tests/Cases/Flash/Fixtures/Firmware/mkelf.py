# Writes a board.virt_aarch64 firmware image: an ELF64 AArch64 executable
# whose .text in the board's flash prints a line on UART0 and powers the
# board off through PSCI. An optional second argument adds a .bss of that
# many bytes in the board's RAM.
#
#   python3 mkelf.py <out.elf> [bss-bytes]
import struct, sys

def words(*ws):
    return b"".join(struct.pack("<I", w) for w in ws)

def image(message, bss):
    code = words(
        0xD2A12001,  # movz x1, #0x0900, lsl #16   (PL011 UART0 at 0x09000000)
        0x10000122,  # adr  x2, message
        0x38401443,  # loop: ldrb w3, [x2], #1
        0x34000063,  # cbz  w3, done
        0x39000023,  # strb w3, [x1]
        0x17FFFFFD,  # b    loop
        0xD2800100,  # done: movz x0, #0x0008
        0xF2B08000,  # movk x0, #0x8400, lsl #16  (PSCI SYSTEM_OFF)
        0xD4000002,  # hvc  #0
        0x14000000,  # b    .
    ) + message + b"\0"
    text_addr = 0x40000000
    bss_addr = 0x40100000
    code_off = 0x100
    shstr = b"\0.text\0.bss\0.shstrtab\0"
    shstr_off = code_off + len(code)
    sh_off = (shstr_off + len(shstr) + 7) & ~7
    loads = [(code_off, text_addr, len(code), len(code), 5)]
    if bss:
        loads.append((0, bss_addr, 0, bss, 6))
    phnum = len(loads)
    sections = [(0, 0, 0, 0, 0, 0, 0)]
    sections.append((1, 1, 6, text_addr, code_off, len(code), 4))
    if bss:
        sections.append((7, 8, 3, bss_addr, 0, bss, 8))
    sections.append((12, 3, 0, 0, shstr_off, len(shstr), 1))
    shnum = len(sections)
    header = b"\x7fELF" + bytes([2, 1, 1, 0]) + bytes(8)
    header += struct.pack("<HHIQQQIHHHHHH", 2, 183, 1, text_addr, 64, sh_off, 0, 64, 56, phnum, 64, shnum, shnum - 1)
    out = bytearray(header)
    for off, addr, filesz, memsz, flags in loads:
        out += struct.pack("<IIQQQQQQ", 1, flags, off, addr, addr, filesz, memsz, 16)
    out += bytes(code_off - len(out))
    out += code + shstr
    out += bytes(sh_off - len(out))
    for name, kind, flags, addr, off, size, align in sections:
        out += struct.pack("<IIQQQQIIQQ", name, kind, flags, addr, off, size, 0, 0, align, 0)
    return bytes(out)

if __name__ == "__main__":
    bss = int(sys.argv[2]) if len(sys.argv) > 2 else 0
    with open(sys.argv[1], "wb") as f:
        f.write(image(b"jet flash: board.virt_aarch64 is up\n", bss))
