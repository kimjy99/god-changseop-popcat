from pathlib import Path
import os
import struct
import subprocess

root=Path(__file__).resolve().parent
os.chdir(root)

dlls = {
    "KERNEL32.dll": "GetModuleHandleW ExitProcess GetTickCount64".split(),
    "USER32.dll": (
        "SetProcessDPIAware LoadCursorW RegisterClassExW CreateWindowExW SystemParametersInfoW "
        "ShowWindow UpdateLayeredWindow SetTimer KillTimer GetAsyncKeyState DefWindowProcW "
        "DestroyWindow PostQuitMessage GetMessageW TranslateMessage DispatchMessageW MessageBoxW"
    ).split(),
    "GDI32.dll": "CreateCompatibleDC CreateDIBSection SelectObject DeleteObject DeleteDC".split(),
}
assembly=[".text"]
for functions in dlls.values():
    for name in functions:
        assembly += [f".global {name}", f"{name}: jmp *iat_{name}(%rip)"]
assembly += [".section .rodata",
             '.global closed_pixels', 'closed_pixels: .incbin "closed.rgba"',
             '.global open_pixels', 'open_pixels: .incbin "open.rgba"',
             '.section .idata,"aw",@progbits', '.p2align 3',
             'import_directory:']
for i in range(len(dlls)):
    assembly.append(f".long ilt_{i}, 0, 0, library_{i}, iat_{i}")
assembly += [".long 0, 0, 0, 0, 0", "import_directory_end:", ".p2align 3"]
for i, functions in enumerate(dlls.values()):
    assembly += [f"ilt_{i}:"] + [f".quad hint_{name}" for name in functions] + [".quad 0"]
assembly += [".p2align 3", "iat_start:"]
for i, functions in enumerate(dlls.values()):
    assembly += [f"iat_{i}:"] + [f"iat_{name}: .quad hint_{name}" for name in functions] + [".quad 0"]
assembly += ["iat_end:"]
for i, (dll, functions) in enumerate(dlls.items()):
    assembly.append(f'library_{i}: .asciz "{dll}"')
    for name in functions:
        assembly += [".p2align 1", f"hint_{name}: .short 0", f'.asciz "{name}"']
assembly += ['.section .reloc,"a",@progbits', 'relocations_start:',
             '.long 0x1000, 12', '.short 0, 0', 'relocations_end:',
             '.section .note.GNU-stack,"",@progbits']
Path("imports.S").write_text("\n".join(assembly)+"\n")

Path("layout.ld").write_text("""ENTRY(player_entry)
SECTIONS {
  . = 0x1000;
  .text : { *(.text .text.*) }
  .rdata ALIGN(0x1000) : { *(.rodata .rodata.*) }
  .idata ALIGN(0x1000) : { *(.idata) }
  .data ALIGN(0x1000) : { *(.data .data.*) *(.bss .bss.*) *(COMMON) BYTE(0) }
  .reloc ALIGN(0x1000) : { *(.reloc) }
  /DISCARD/ : { *(.eh_frame) *(.note*) *(.comment) }
}
""")

def command(*args):
    return subprocess.check_output(args,text=True)

command("gcc","-c","-O2","-std=c11","-Wall","-Wextra","-Werror",
        "-mabi=ms","-mno-red-zone","-ffreestanding","-fpie","-fno-stack-protector",
        "-fno-asynchronous-unwind-tables","-fno-unwind-tables",
        "-fno-tree-loop-distribute-patterns","player.c","-o","player.o")
command("as","--64","imports.S","-o","imports.o")
command("ld","-static","-T","layout.ld","-o","player.elf","player.o","imports.o")
sections=[]
section_flags={".text":0x60000020,".rdata":0x40000040,".idata":0xc0000040,
               ".data":0xc0000040,".reloc":0x42000040}
for row in command("objdump","-h","player.elf").splitlines():
    pieces=row.split()
    if len(pieces)>5 and pieces[1] in section_flags:
        name=pieces[1]
        addresses=int(pieces[3],16)
        command("objcopy","--dump-section",f"{name}={name[1:]}.bin","player.elf")
        blob=Path(f"{name[1:]}.bin").read_bytes()
        assert len(blob)==int(pieces[2],16) and addresses%4096==0
        sections.append((name,addresses,blob,section_flags[name]))
assert len(sections)==5
symbols={}
for line in command("nm","--defined-only","player.elf").splitlines():
    if len(line.split())==3:
        address,_,name=line.split()
        symbols[name]=int(address,16)
assert not command("nm","-u","player.elf").strip()

def align(value,step):
    return (value+step-1)//step*step

pack_into=struct.pack_into
optional=bytearray(240)
pack_into("<HBB",optional,0,0x20b,1,0)
pack_into("<IIIII",optional,4,align(len(sections[0][2]),512),
          sum(align(len(blob),512) for _,_,blob,_ in sections[1:]),0,
          symbols["player_entry"],sections[0][1])
pack_into("<QII",optional,24,0x140000000,4096,512)
pack_into("<HHHHHH",optional,40,6,0,0,0,6,0)
pack_into("<III",optional,52,0,align(max(rva+len(blob) for _,rva,blob,_ in sections),4096),512)
pack_into("<IHH",optional,64,0,2,0x8160) # GUI; ASLR, high-entropy VA, NX, terminal-server aware.
pack_into("<QQQQII",optional,72,1024*1024,4096,1024*1024,4096,0,16)
for index,begin,end in ((1,"import_directory","import_directory_end"),
                        (5,"relocations_start","relocations_end"),
                        (12,"iat_start","iat_end")):
    pack_into("<II",optional,112+index*8,symbols[begin],symbols[end]-symbols[begin])

dos=bytearray(128)
dos[:2]=b"MZ"
pack_into("<HHHH",dos,2,128,1,0,4)
pack_into("<I",dos,60,128)
stub=b"This program requires Windows.\r\n"
dos[64:64+len(stub)]=stub
coff=struct.pack("<HHIIIHH",0x8664,len(sections),0,0,0,len(optional),0x0022)
header=bytes(dos)+b"PE\0\0"+coff+bytes(optional)
# Five section headers total 200 bytes, hence the complete header needs 1 KiB.
headers_size=align(len(header)+len(sections)*40,512)
pack_into("<I",optional,60,headers_size)
header=bytes(dos)+b"PE\0\0"+coff+bytes(optional)
payload=b""
offset=headers_size
for name,rva,blob,flags in sections:
    physical_size=align(len(blob),512)
    header+=struct.pack("<8sIIIIIIHHI",name.encode(),len(blob),rva,physical_size,offset,0,0,0,0,flags)
    payload+=blob.ljust(physical_size,b"\0")
    offset+=physical_size
exe=root.parent/"ShinChangseop-PopCat.exe"
exe.write_bytes(header.ljust(headers_size,b"\0")+payload)
print(exe,exe.stat().st_size)
