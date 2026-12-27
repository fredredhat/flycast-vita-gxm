@ Decode OpDesc.decode into SHIL. Layout from sh4_opcode_list.cpp dec_Fill.
@ Input r4=front state, r5=next SHIL, r6=PC, r7=opcode, r9:r8=descriptor.
@ Output r0=success, r5=next SHIL. Caller reserves nine slots for DIV0S.
.p2align 2
.type asm01_generic,%function
asm01_generic:
    push {r8,lr}
    orrs r12, r8, r9
    beq .Lgfail
    cmp r7, #0xf000
    blo .Lgargs
    ldr r12, [r4,#24]
    orr r12, r12, #4
    str r12, [r4,#24]
    ldr r12, [r4,#16]
    tst r12, #0x80000             @ FPSCR.PR requires the fallback path
    bne .Lgfail
.Lgargs:
    @ Decode s first. A compound d can provide the third operand too.
    mov r2, #0
    mov r3, #0
    ubfx r0, r8, #8, #8
    bl .Lgparam
    mov r10, r0
    mov r11, r1
    ubfx r0, r8, #16, #8
    bl .Lgparam
    @ d = r0:r1, s = r10:r11, extra operand = r2:r3 (value:type).
    lsr r12, r8, #24
    uxtb r8, r8
    cmp r8, #68
    bhs .Lgfail
    cmp r12, #14
    addls pc, pc, r12, lsl #2
    b .Lgfail
    b .Lgreadsr
    b .Lgbinary
    b .Lgunary
    b .Lgread
    b .Lgwrite
    b .Lgfipr
    b .LgwriteT
    b .Lgdt
    b .Lgshift
    b .Lgrot
    b .Lgext
    b .Lgmul
    b .Lgdiv0
    b .Lgadc
    b .Lgnegc

.Lgreadsr:
    new_op 0
    set_param RD, r0, r1
    set_param S1, 69, 2
    new_op 10
    set_param RD, r0, r1
    set_param S1, r0, r1
    set_param S2, 70, 2
    b .Lgok
.Lgbinary:
    new_op r8
    tst r9, #1
    beq .Lgbin_args
    set_param RD, r0, r1
.Lgbin_args:
    set_param S1, r0, r1
    set_param S2, r10, r11
    cmp r3, #0
    beq .Lgok
    set_param S3, r2, r3
    b .Lgok
.Lgunary:
    cmp r8, #0
    bne .Lground
    cmp r1, #4
    cmpne r11, #4
    moveq r8, #1                 @ MOV64 for FMOV with SZ=1
.Lground:
    cmp r8, #42
    bne .Lgun_emit
    ldr r12, [r4,#16]
    and r12, r12, #3
    cmp r12, #1
    moveq r8, #43                @ CVT_I2F_Z
.Lgun_emit:
    new_op r8
    tst r9, #1
    bne .Lgnodest
    set_param RD, r0, r1
    set_param S1, r10, r11
    b .Lgok
.Lgnodest:
    set_param S1, r0, r1
    b .Lgok

.Lgread:
    mov r8, #1
    b .Lgmemory
.Lgwrite:
    mov r8, #2
.Lgmemory:
    @ Omit zero displacement, keeping R0 index operands intact.
    cmp r3, #1
    cmpeq r2, #0
    moveq r3, #0
    ldr r12, [r4,#24]
    orr r12, r12, r8
    str r12, [r4,#24]
    cmp r1, #4
    cmpne r11, #4
    lsleq r9, r9, #1
    cmp r8, #2
    beq .Lgstore
    new_op 5
    set_param RD, r0, r1
    set_param S1, r10, r11
    cmp r3, #0
    beq .Lgload_flags
    set_param S3, r2, r3
.Lgload_flags:
    cmp r9, #0
    rsbmi r9, r9, #0
    str r9, [r5,#-216]
    bpl .Lgok
    cmp r0, r10                  @ MOV @Rn+,Rn suppresses postincrement
    beq .Lgok
    new_op 13
    set_param RD, r10, r11
    set_param S1, r10, r11
    set_param S2, r9, 1
    b .Lgok
.Lgstore:
    mov r8, #0
    cmp r9, #0
    bpl .Lgwrite_now
    @ Defer predecrement when the source aliases the address or the MMU
    @ can fault. The store still addresses the decremented location.
    ldr r12, [r4,#20]
    cmp r12, #0
    bne .Lgdefer
    cmp r0, r10
    beq .Lgdefer
    rsb r9, r9, #0
    new_op 14
    set_param RD, r0, r1
    set_param S1, r0, r1
    set_param S2, r9, 1
    b .Lgwrite_now
.Lgdefer:
    mov r8, #1
    mov r2, r9
    mov r3, #1
    rsb r9, r9, #0
.Lgwrite_now:
    new_op 6
    str r9, [r5,#-216]
    set_param S1, r0, r1
    set_param S2, r10, r11
    cmp r3, #0
    beq .Lgwrite_done
    set_param S3, r2, r3
.Lgwrite_done:
    cmp r8, #0
    beq .Lgok
    new_op 14
    set_param RD, r0, r1
    set_param S1, r0, r1
    set_param S2, r9, 1
    b .Lgok

.Lgfipr:
    add r2, r0, #3
    new_op r8
    set_param RD, r2, 3
    b .Lgbin_args
.LgwriteT:
    new_op r8
    set_param RD, 70, 2
    b .Lgbin_args
.Lgdt:
    new_op 14
    set_param RD, r0, r1
    set_param S1, r0, r1
    set_param S2, r10, r11
    new_op 46
    set_param RD, 70, 2
    set_param S1, r0, r1
    set_param S2, 0, 1
    b .Lgok
.Lgshift:
    cmp r9, #1
    bne .Lgshift_emit
    cmp r8, #16
    beq .Lgleft_T
    b .Lgright_T
.Lgrot:
    @ ROTL is ROR #31. SWAP.W is ROR #16 with T updates inhibited.
    cmp r9, #0
    rsbmi r9, r9, #0
    movmi r3, #1
    movpl r3, #0
    tst r9, #0x1000
    and r9, r9, #31
    bne .Lgshift_emit
    cmp r3, #1
    beq .Lgleft_T
.Lgright_T:
    new_op 9
    set_param RD, 70, 2
    set_param S1, r10, r11
    set_param S2, 1, 1
    b .Lgshift_emit
.Lgleft_T:
    new_op 17
    set_param RD, 70, 2
    set_param S1, r10, r11
    set_param S2, 31, 1
.Lgshift_emit:
    new_op r8
    set_param RD, r0, r1
    set_param S1, r10, r11
    set_param S2, r9, 1
    b .Lgok
.Lgext:
    cmp r9, #1
    moveq r2, #255
    movwne r2, #65535
    new_op r8
    set_param RD, r0, r1
    set_param S1, r10, r11
    set_param S2, r2, 1
    b .Lgok
.Lgmul:
    mov r8, #0
    cmp r9, #16
    moveq r8, #31
    cmn r9, #16
    moveq r8, #32
    cmn r9, #32
    moveq r8, #33
    cmp r9, #64
    moveq r8, #34
    cmn r9, #64
    moveq r8, #35
    cmp r8, #0
    beq .Lgfail
    new_op r8
    set_param RD, 63, 2
    cmp r8, #34
    blo .Lgbin_args
    set_param D2, 62, 2
    b .Lgbin_args
.Lgdiv0:
    @ Safe sequence. DIV1 and ROTCL that follow remain distinct guest ops.
    mvn r2, #0x300
    new_op 9
    set_param RD, 69, 2
    set_param S1, 69, 2
    set_param S2, r2, 1
    cmp r9, #1
    bne .Lgdivsigned
    new_op 0
    set_param RD, 70, 2
    set_param S1, 0, 1
    b .Lgok
.Lgdivsigned:
    @ Q = Rn[31], M = Rm[31], T = Q xor M
    new_op 18
    set_param RD, 70, 2
    set_param S1, r0, r1
    set_param S2, 31, 1
    new_op 9
    set_param RD, 70, 2
    set_param S1, 70, 2
    set_param S2, 256, 1
    new_op 10
    set_param RD, 69, 2
    set_param S1, 69, 2
    set_param S2, 70, 2
    new_op 18
    set_param RD, 70, 2
    set_param S1, r10, r11
    set_param S2, 31, 1
    new_op 9
    set_param RD, 70, 2
    set_param S1, 70, 2
    set_param S2, 512, 1
    new_op 10
    set_param RD, 69, 2
    set_param S1, 69, 2
    set_param S2, 70, 2
    new_op 11
    set_param RD, 70, 2
    set_param S1, r0, r1
    set_param S2, r10, r11
    new_op 17
    set_param RD, 70, 2
    set_param S1, 70, 2
    set_param S2, 31, 1
    b .Lgok
.Lgadc:
    new_op r8
    set_param RD, r0, r1
    set_param D2, 70, 2
    set_param S1, r0, r1
    set_param S2, r10, r11
    set_param S3, 70, 2
    b .Lgok
.Lgnegc:
    new_op r8
    set_param RD, r0, r1
    set_param D2, 70, 2
    set_param S1, r10, r11
    set_param S2, 70, 2
.Lgok:
    mov r0, #1
    pop {r8,pc}
.Lgfail:
    mov r0, #0
    pop {r8,pc}

@ Decode one DecParam. r0 returns the scalar, register ID or vector base,
@ r1 its SHIL type. r2,r3 are overwritten only for compound operands.
.Lgparam:
    mov r1, #1
    cmp r0, #36
    addls pc, pc, r0, lsl #2
    b .Lgfail
    b .Lgpc2
    b .Lgpc4
    b .Lgsmall
    b .Lgsmall
    b .Lgsmall
    b .Lginv2
    b .Lgonefloat
    b .Lgsimm
    b .Lguimm
    b .Lgrzero
    b .Lgrn
    b .Lgrm
    b .Lgfrn
    b .Lgfrnsz
    b .Lgfrm
    b .Lgfrmsz
    b .Lgfpn
    b .LgfvN
    b .LgfvM
    b .Lgxmtrx
    b .Lgfmac
    b .Lgfpul
    b .LgT
    b .Lgstatus
    b .Lgsreg
    b .Lgcreg
    b .Lgrnd
    b .Lgrnd
    b .Lgrnd
    b .Lgrnr0
    b .Lgrmr0
    b .Lgrmd
    b .Lgrmd
    b .Lgrmd
    b .Lggbr
    b .Lggbr
    b .Lggbr

.Lgpc2:
    uxtb r0, r7
    add r0, r6, r0, lsl #1
    add r0, r0, #4
    bx lr
.Lgpc4:
    uxtb r0, r7
    add r0, r6, r0, lsl #2
    add r0, r0, #4
    bic r0, r0, #3
    bx lr
.Lgsmall:
    sub r0, r0, #2
    bx lr
.Lginv2:
    mvn r0, #2
    bx lr
.Lgonefloat:
    mov r0, #0x3f800000
    bx lr
.Lgsimm:
    sxtb r0, r7
    bx lr
.Lguimm:
    uxtb r0, r7
    bx lr

.Lgrzero:
    mov r0, #0
    b .Lgreg
.Lgrn:
    ubfx r0, r7, #8, #4
    b .Lgreg
.Lgrm:
    ubfx r0, r7, #4, #4
.Lgreg:
    mov r1, #2
    bx lr
.Lgfrnsz:
    ubfx r0, r7, #8, #4
    b .Lgsz
.Lgfrmsz:
    ubfx r0, r7, #4, #4
.Lgsz:
    ldr r12, [r4,#16]
    tst r12, #0x100000
    beq .Lgfloat
    tst r0, #1
    bic r0, r0, #1
    addne r0, r0, #32
    addeq r0, r0, #16
    mov r1, #4
    bx lr
.Lgfrn:
    ubfx r0, r7, #8, #4
    b .Lgfloat
.Lgfmac:
    mov r2, #16
    mov r3, #3
.Lgfrm:
    ubfx r0, r7, #4, #4
.Lgfloat:
    add r0, r0, #16
    mov r1, #3
    bx lr
.Lgfpn:
    ubfx r0, r7, #8, #4
    bic r0, r0, #1
    add r0, r0, #16
    mov r1, #4
    bx lr
.LgfvN:
    ubfx r0, r7, #8, #4
    bic r0, r0, #3
    add r0, r0, #16
    mov r1, #7
    bx lr
.LgfvM:
    ubfx r0, r7, #8, #2
    lsl r0, r0, #2
    add r0, r0, #16
    mov r1, #7
    bx lr
.Lgxmtrx:
    mov r0, #32
    mov r1, #9
    bx lr
.Lgfpul:
    mov r0, #65
    b .Lgreg
.LgT:
    mov r0, #70
    b .Lgreg
.Lgstatus:
    mov r0, #69
    b .Lgreg
.Lgsreg:
    adr r12, .Lgsregs
    b .Lglookup
.Lgcreg:
    adr r12, .Lgcregs
.Lglookup:
    ubfx r0, r7, #4, #4
    ldrb r0, [r12,r0]
    cmp r0, #255
    beq .Lgfail
    b .Lgreg
.Lgsregs:
    .byte 62,63,64,59,255,65,72,255,255,255,255,255,255,255,255,60
.Lgcregs:
    .byte 67,56,61,57,58,255,255,255,48,49,50,51,52,53,54,55

.Lgrnd:
    sub r12, r0, #26
    and r2, r7, #15
    lsl r2, r2, r12
    mov r3, #1
    b .Lgrn
.Lgrmd:
    sub r12, r0, #31
    and r2, r7, #15
    lsl r2, r2, r12
    mov r3, #1
    b .Lgrm
.Lgrnr0:
    mov r2, #0
    mov r3, #2
    b .Lgrn
.Lgrmr0:
    mov r2, #0
    mov r3, #2
    b .Lgrm
.Lggbr:
    sub r12, r0, #34
    uxtb r2, r7
    lsl r2, r2, r12
    mov r3, #1
    mov r0, #56
    b .Lgreg
.size asm01_generic, .-asm01_generic
