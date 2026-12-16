"""Find a function of deadspace2.exe in deadspace3.exe by a masked signature.
usage: port.py DS2_EXE DS3_EXE DS2_VA [ninstr]
Masks call/jmp rel32 and any 4-byte immediate/displacement that points into the image."""
import struct, sys
import pefile, capstone
from capstone import x86

def load(p):
    pe = pefile.PE(p, fast_load=True); img = pe.get_memory_mapped_image()
    t = next(s for s in pe.sections if s.Name.startswith(b'.text'))
    return pe.OPTIONAL_HEADER.ImageBase, img, t

b2, img2, t2 = load(sys.argv[1]); b3, img3, t3 = load(sys.argv[2])
va = int(sys.argv[3], 16); n = int(sys.argv[4]) if len(sys.argv) > 4 else 24
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
code = img2[va - b2: va - b2 + n * 15]
pat = []
for ins in md.disasm(code, va, n):
    bs = list(ins.bytes); mask = [True] * len(bs)
    if ins.group(x86.X86_GRP_JUMP) or ins.group(x86.X86_GRP_CALL):
        if len(bs) >= 5 and bs[0] in (0xE8, 0xE9): mask[1:5] = [False] * 4
        elif len(bs) >= 6 and bs[0] == 0x0F: mask[2:6] = [False] * 4
    c = ins.disp_offset if hasattr(ins, 'disp_offset') else 0
    for off, size in ((ins.disp_offset, ins.disp_size), (ins.imm_offset, ins.imm_size)):
        if size == 4:
            v = struct.unpack_from('<I', bytes(bs), off)[0]
            if b2 <= v < b2 + 0x2000000: mask[off:off + 4] = [False] * 4
    for byte, m in zip(bs, mask): pat.append(byte if m else None)
    print(f"  {ins.address:08x} {ins.mnemonic} {ins.op_str}")
text = 'hex: ' + ' '.join('??' if p is None else f'{p:02X}' for p in pat)
print(text)
t = img3[t3.VirtualAddress:t3.VirtualAddress + t3.Misc_VirtualSize]
first = next(i for i, p in enumerate(pat) if p is not None)
anchor = bytes([pat[first]]); hits = []
i = t.find(anchor)
while i != -1 and len(hits) < 20:
    s = i - first
    if s >= 0 and all(p is None or t[s + k] == p for k, p in enumerate(pat)): hits.append(b3 + t3.VirtualAddress + s)
    i = t.find(anchor, i + 1)
print("DS3 matches:", [f"{h:08x}" for h in hits])
