exec(open('gen_boss.py').read().split("out={}")[0])
both=f"""
push {{r4, r5, r6, r7, lr}}
ldr r0, ={REC:#x}
ldr r1, [r0]
mov r2, r1, lsr #12
and r2, r2, #0xF
cmp r2, #6
ldreq r3, ={0x804CD0:#x}
moveq r0, #0x10C
beq found
cmp r2, #2
bne done
ldr r3, ={0x804CE0:#x}
mov r0, #0x5C
found:
ldr r3, [r3]
cmp r3, #0
beq done
ldr r3, [r3, #0x10]
cmp r3, #0
beq done
add r3, r3, r0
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
cmp r2, #6
ldreq r7, ={0xC71FBC4F:#x}
streq r7, [r4, #8]
beq done
ldr r7, ={0x1448B48C:#x}
str r7, [r4, #0x1C]
ldr r7, ={0xDEAC773C:#x}
str r7, [r4, #0x20]
done:
pop {{r4, r5, r6, r7, pc}}
"""
cM=0x792380; wM=asm(member,cM); cP=cM+len(wM)*4; wP=asm(party,cP); assert cP+len(wP)*4<=0x792400
cI=0x7921B0; wI=asm(itemlist,cI); assert cI+len(wI)*4<=0x792200
aB=asm(both,0)
code=["[ボス保存・ボス技保存（L+Y）]","503003F4 0BF803F5",
 "005196BC E3A0A001"]+cave_writes(cI,wI)+cave_writes(cM,wM)+cave_writes(cP,wP)+[
 "0047D4CC %08X"%cI,"0047D4C8 E51FF004","00523C24 %08X"%cM,"00523C20 E51FF004","005C2B6C %08X"%cP,"005C2B68 E51FF004",
 "DD000000 00000A00","F0F00000 %08X"%(((len(aB)+1)//2)*8)]+lines(aB)+["D2000000 00000000",
 "{カーソルを合わせて L+Y。スナック（スナック一覧 / おとも / ポケット）→ 神祖竜スカーギラン（C71FBC4F）。ジャラ（アイテムリストのジャラ欄）→ ジャラワザ 暗黒邪竜破（1448B48C）・ジャラブレイク 終焉の大轟雷（DEAC773C）。ON の間、ロード時の技チェック（0x51956C）は全部「正常」を返す（0x5196BC and fp,fp,sl → mov sl,#1）ので、表に無い技でも振り直されない。3gx のジャラ / スナックエディターと同時に ON にしない}"]
code+=["", "[ボス保存・ボス技保存 OFF]", "503003F4 0BF803F5", "005196BC E00BB00A", "D2000000 00000000",
 "{ロード時の技チェックを元に戻す（仕込みは再起動まで残るが記録するだけ）}"]
open('boss.txt','w',encoding='utf-8').write("\n".join(code)+"\n")
print("\n".join(dis(aB,0)))
