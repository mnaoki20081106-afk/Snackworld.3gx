from keystone import *
from capstone import *
import struct
ks=Ks(KS_ARCH_ARM,KS_MODE_ARM); cs=Cs(CS_ARCH_ARM,CS_MODE_ARM)
def asm(src,addr):
    enc,_=ks.asm(src,addr); b=bytes(enc)
    assert len(b)%4==0
    return [struct.unpack_from('<I',b,i)[0] for i in range(0,len(b),4)]
REC=0x8B8E00
member=f"""
add r1, r4, #0xCD0
add r0, r1, r0, lsl #2
push {{r1, r2}}
ldr r1, [r0, #8]
cmp r1, #0
ldrne r1, [r1]
ldrne r2, ={REC:#x}
strne r1, [r2]
pop {{r1, r2}}
ldr pc, =0x523C28
"""
party=f"""
add r0, r5, r0, lsl #2
ldr r5, [r0, #0xCD8]
push {{r1, r2}}
cmp r5, #0
beq pskip
ldr r1, [r5]
mov r2, r1, lsr #12
and r2, r2, #0xF
cmp r2, #6
ldrne r1, [r5, #4]
ldr r2, ={REC:#x}
str r1, [r2]
pskip:
pop {{r1, r2}}
ldr pc, =0x5C2B70
"""
itemlist=f"""
add r0, r5, r0, lsl #2
ldr r5, [r0, #0xCD8]
push {{r1, r2}}
cmp r5, #0
ldrne r1, [r5]
ldrne r2, ={REC:#x}
strne r1, [r2]
pop {{r1, r2}}
ldr pc, =0x47D4D0
"""
def action(cat, glob, descoff, writes):
    w="\n".join(f"ldr r7, ={v:#x}\nstr r7, [r4, #{o:#x}]" for o,v in writes)
    return f"""
push {{r4, r5, r6, r7, lr}}
ldr r0, ={REC:#x}
ldr r1, [r0]
mov r2, r1, lsr #12
and r2, r2, #0xF
cmp r2, #{cat}
bne done
ldr r3, ={glob:#x}
ldr r3, [r3]
cmp r3, #0
beq done
ldr r3, [r3, #0x10]
cmp r3, #0
beq done
add r3, r3, #{descoff:#x}
ldr r4, [r3, #4]
cmp r4, #0
beq done
ldrh r5, [r3, #0x14]
ldr r6, =0xFFF
and r6, r1, r6
cmp r6, r5
bhs done
ldrh r5, [r3, #0x16]
mla r4, r6, r5, r4
ldr r7, [r4, #4]
cmp r7, r1
bne done
{w}
done:
pop {{r4, r5, r6, r7, pc}}
"""
def lines(words):
    if len(words)%2: words=words+[0]
    return [f"{words[i]:08X} {words[i+1]:08X}" for i in range(0,len(words),2)]
def cave_writes(addr,words): return [f"{addr+4*i:08X} {w:08X}" for i,w in enumerate(words)]
def dis(words,addr):
    b=b''.join(struct.pack('<I',w) for w in words)
    return [f"  {i.address:08X} {i.mnemonic} {i.op_str}" for i in cs.disasm(b,addr)]
out={}
# snack
cM=0x792380; wM=asm(member,cM); cP=cM+len(wM)*4; wP=asm(party,cP)
assert cP+len(wP)*4<=0x792400, hex(cP+len(wP)*4)
aS=asm(action(6,0x804CD0,0x10C,[(0x08,0xC71FBC4F)]),0)
# jara
cI=0x7921B0; wI=asm(itemlist,cI); assert cI+len(wI)*4<=0x792200
aJ=asm(action(2,0x804CE0,0x5C,[(0x1C,0x1448B48C),(0x20,0xDEAC773C)]),0)
hdr="503003F4 0BF803F5"
snack=["[選択中のスナックをボスに（L+Y）]",hdr]+cave_writes(cM,wM)+cave_writes(cP,wP)+[
 "00523C24 %08X"%cM,"00523C20 E51FF004","005C2B6C %08X"%cP,"005C2B68 E51FF004",
 "DD000000 00000A00","F0F00000 %08X"%(((len(aS)+1)//2)*8)]+lines(aS)+["D2000000 00000000",
 "{スナック一覧 / おとも / ポケットでカーソルを合わせて L+Y。神祖竜スカーギラン（C71FBC4F）になる。3gx のスナックエディターと同時に ON にしない}"]
jara=["[選択中のジャラのワザとブレイクをボス技に（L+Y）]",hdr]+cave_writes(cI,wI)+[
 "0047D4CC %08X"%cI,"0047D4C8 E51FF004",
 "DD000000 00000A00","F0F00000 %08X"%(((len(aJ)+1)//2)*8)]+lines(aJ)+["D2000000 00000000",
 "{アイテムリストのジャラ欄でカーソルを合わせて L+Y。ジャラワザ = 暗黒邪竜破（1448B48C）、ジャラブレイク = 終焉の大轟雷（DEAC773C）。3gx のジャラエディターと同時に ON にしない}"]
open('boss_snack.txt','w',encoding='utf-8').write("\n".join(snack)+"\n")
open('boss_waza.txt','w',encoding='utf-8').write("\n".join(jara)+"\n")
print("\n".join(snack)); print(); print("\n".join(jara))
print("\n".join(dis(wM,cM)+dis(wP,cP)+dis(wI,cI)))
print("\n".join(dis(aS,0)))
