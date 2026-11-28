"""Wrap a raw app.bin in a minimal PI32v2 ELF so llvm-objdump can disassemble it.
usage: mkelf.py app.bin XIP_HEX out.elf"""
import struct,sys
data=open(sys.argv[1],'rb').read(); addr=int(sys.argv[2],16); out=sys.argv[3]
shstr=b'\0.text\0.shstrtab\0'
ehsz=52; off_text=0x100; off_str=off_text+len(data); off_sh=(off_str+len(shstr)+3)&~3
eh=b'\x7fELF\x01\x01\x01'+bytes(9)+struct.pack('<HHIIIIIHHHHHH',2,241,1,addr,0,off_sh,0,ehsz,0,0,40,3,2)
sh=bytes(40)+struct.pack('<IIIIIIIIII',1,1,6,addr,off_text,len(data),0,0,2,0)+struct.pack('<IIIIIIIIII',7,3,0,0,off_str,len(shstr),0,0,1,0)
buf=bytearray(off_sh+len(sh)); buf[:len(eh)]=eh; buf[off_text:off_str]=data; buf[off_str:off_str+len(shstr)]=shstr; buf[off_sh:]=sh
open(out,'wb').write(buf)
