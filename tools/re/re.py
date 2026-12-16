"""Static helpers for reverse engineering deadspace3.exe (never runs the game).
usage: re.py EXE str <text>        -> VA of the string and code refs (imm32 operands)
       re.py EXE dis <va> [count]   -> disassemble
       re.py EXE refs <va>          -> code locations whose instruction bytes contain imm32 va
"""
import struct, sys
import pefile, capstone

exe = sys.argv[1]
pe = pefile.PE(exe, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
img = pe.get_memory_mapped_image()
text = next(s for s in pe.sections if s.Name.startswith(b'.text'))
tbeg = base + text.VirtualAddress
tend = tbeg + text.Misc_VirtualSize
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

def off2va(o): return base + pe.get_rva_from_offset(o)
def raw(va, n): r = va - base; return img[r:r+n]

def refs(va):
    needle = struct.pack('<I', va)
    t = img[text.VirtualAddress:text.VirtualAddress + text.Misc_VirtualSize]
    out = []; i = t.find(needle)
    while i != -1:
        out.append(tbeg + i); i = t.find(needle, i + 1)
    return out

def dis(va, count=40):
    for ins in md.disasm(raw(va, count * 15), va, count):
        print(f"{ins.address:08x}  {ins.bytes.hex(' '):<30} {ins.mnemonic} {ins.op_str}")

def strva(s):
    data = bytes(img)
    i = data.find(s.encode() + b'\0')
    while i != -1 and data[i-1] != 0: i = data.find(s.encode() + b'\0', i + 1)
    return base + i if i != -1 else None

cmd = sys.argv[2]
if cmd == 'str':
    va = strva(sys.argv[3]); print(f"string VA {va:08x}")
    for r in refs(va): print(f"  ref at operand {r:08x}")
elif cmd == 'dis':
    dis(int(sys.argv[3], 16), int(sys.argv[4]) if len(sys.argv) > 4 else 40)
elif cmd == 'refs':
    for r in refs(int(sys.argv[3], 16)): print(f"{r:08x}")

def calls(target):
    t = img[text.VirtualAddress:text.VirtualAddress + text.Misc_VirtualSize]
    out = []
    for i in range(len(t) - 5):
        if t[i] in (0xE8, 0xE9):
            rel = struct.unpack_from('<i', t, i + 1)[0]
            if tbeg + i + 5 + rel == target: out.append(tbeg + i)
    return out

if cmd == 'calls':
    for c in calls(int(sys.argv[3], 16)): print(f"{c:08x}")

if cmd == 'ptrs':  # anywhere in the image (vtables, tables)
    needle = struct.pack('<I', int(sys.argv[3], 16)); data = bytes(img); i = data.find(needle)
    while i != -1:
        print(f"{base + i:08x}"); i = data.find(needle, i + 1)

if cmd == 'scan':  # masked pattern over .text
    sys.path.insert(0, '.')
    toks = sys.argv[3].split()
    pat = [None if t in ('?', '??') else int(t, 16) for t in toks]
    t = bytes(img[text.VirtualAddress:text.VirtualAddress + text.Misc_VirtualSize])
    first = next(i for i, p in enumerate(pat) if p is not None)
    i = t.find(bytes([pat[first]])); n = 0
    while i != -1 and n < 30:
        s = i - first
        if s >= 0 and s + len(pat) <= len(t) and all(p is None or t[s + k] == p for k, p in enumerate(pat)):
            print(f"{tbeg + s:08x}"); n += 1
        i = t.find(bytes([pat[first]]), i + 1)

if cmd == 'near':  # refs to imm/disp VA, then disassemble N instructions after each, grep a substring
    target = int(sys.argv[3], 16); needle = sys.argv[4]; n = int(sys.argv[5]) if len(sys.argv) > 5 else 12
    for r in refs(target):
        # find the instruction start: try a few bytes back
        for back in range(1, 4):
            ins = list(md.disasm(raw(r - back, 16), r - back, 1))
            if ins and ins[0].address + ins[0].size > r + 3:
                start = ins[0].address; break
        else: continue
        lines = [f"{i.address:08x} {i.mnemonic} {i.op_str}" for i in md.disasm(raw(start, n * 15), start, n)]
        if any(needle in l for l in lines): print("\n".join(lines)); print('--')
