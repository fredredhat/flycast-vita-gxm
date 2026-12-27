@ Flycast GXM41 ASM02 (ASM01 decoder) - raw SH-4 words to SHIL, ARMv7-A.
@ C++ supplies the opcode descriptor table shared with the interpreter.
@ The decoder does not call rec_oph, the C++ decoder, or the SSA optimizer.
.syntax unified
.arch armv7-a
.arm
.fpu neon
.text
.p2align 2
#include "macros.inc"

.global asm01_decode
.type asm01_decode,%function
asm01_decode:
    push {r4-r11,r12,lr}
    mov r4, r0
    ldr r5, [r4]                @ reusable output (512 slots)
    ldr r6, [r4, #4]            @ guest PC
    mov r0, #0
    str r0, [r4, #24]           @ idle flags
    str r0, [r4, #28]           @ delay slot
    str r0, [r4, #32]           @ count
    str r0, [r4, #48]           @ has_jcond
    str r0, [r4, #52]           @ cycles
    str r0, [r4, #56]           @ guest count
    str r0, [r4, #64]           @ uses FPU
    mvn r0, #0
    str r0, [r4, #36]           @ branch
    str r0, [r4, #40]           @ next
    str r0, [r4, #44]           @ no terminator yet
.Lfetch:
    mov r0, r6
    mov r1, r4
    ldr r12, [r4, #12]
    blx r12
    cmp r0, #65536
    bhs .Lread_fail
    mov r7, r0
    ldr r10, [r4, #60]
    ldr r10, [r10, r7, lsl #2]
    ldr r11, [r10, #16]         @ type flags
    ldr r0, [r4, #56]
    add r0, r0, #1
    str r0, [r4, #56]
    ldr r0, [r4, #20]
    cmp r0, #0
    beq .Lnommu
    ldrb r1, [r10, #25]
    cmp r1, #1
    movlo r1, #1
    b .Lcycles
.Lnommu:
    ldr r1, [r4, #72]
    cmp r7, #0xf000
    movlo r1, #1
.Lcycles:
    ldr r2, [r4, #52]
    add r2, r2, r1
    str r2, [r4, #52]
    tst r11, #2048
    beq .Lno_fpu
    ldr r0, [r4, #76]
    cmp r0, #0
    bne .Lfpu_fail
    mov r0, #1
    str r0, [r4, #64]
.Lno_fpu:
    ldr r0, [r4, #28]
    cmp r0, #0
    beq .Lclassify
    tst r11, #2
    bne .Lillegal
.Lclassify:
    ldr r8, [r10, #40]
    ldr r9, [r10, #44]
    orrs r0, r8, r9
    beq .Lspecial
    @ Keep GUI06's DIV32 recognizer whenever DynarecSafeMode is off.
    lsr r0, r8, #24
    cmp r0, #12                 @ DM_DIV0
    ldreq r0, [r4, #96]
    cmpeq r0, #1
    beq .Lgui06
    bl asm01_generic
    cmp r0, #0
    bne .Ldone_word
    ldr r10, [r4, #60]
    ldr r10, [r10, r7, lsl #2]
    ldr r11, [r10, #16]
    b .Lifb

.Lspecial:
    @ Compact classification of the special encodings in GUI06.
    cmp r7, #0
    cmpne r7, #9
    beq .Ldone_word
    cmp r7, #0xb
    beq .Lrts
    cmp r7, #0x2b
    beq .Lrte
    movw r0, #0xf3fd
    cmp r7, r0
    beq .Lfschg
    movw r0, #0xfbfd
    cmp r7, r0
    beq .Lfrchg
    lsr r0, r7, #12
    cmp r0, #10
    cmpne r0, #11
    beq .Ldirect
    lsr r0, r7, #8
    bic r0, r0, #6
    cmp r0, #0x89
    beq .Lconditional
    ubfx r1, r7, #8, #4          @ Rn ID
    bic r0, r7, #0xf00
    cmp r0, #0x93
    cmpne r0, #0xa3
    cmpne r0, #0xb3
    beq .Ldone_word
    cmp r0, #0x23
    cmpne r0, #3
    beq .Lrelative
    sub r0, r0, #0x4000
    cmp r0, #0x2b
    cmpne r0, #0x0b
    beq .Lindirect
    cmp r0, #0x0e
    beq .Lldcsr
    cmp r0, #0x24
    cmpne r0, #0x25
    beq .Lrotate
.Lifb:
    @ Existing interpreter services for non-translated opcodes and PR=1.
    and r0, r11, #1
    add r1, r6, #2
    new_op 4
    set_param S1, r0, 1
    set_param S2, r1, 1
    set_param S3, r7, 1
    tst r11, #2
    bne .Lifb_pc
    tst r11, #16
    beq .Ldone_word
    ldr r0, [r4, #28]
    cmp r0, #0
    bne .Ldone_word
    mov r0, #0
    str r1, [r4, #36]
    str r0, [r4, #44]
    b .Lfinish_word
.Lifb_pc:
    new_op 2
    set_param RD, 73, 2
    set_param S1, 66, 2
    mov r0, #8
    b .Lno_delay
.Lconditional:
    sxtb r0, r7
    add r0, r6, r0, lsl #1
    add r0, r0, #4
    str r0, [r4, #36]
    tst r7, #0x200
    movne r0, #16
    moveq r0, #17
    tst r7, #0x400
    beq .Lno_delay
    mov r1, #1
    str r1, [r4, #48]
    new_op 3
    set_param RD, 73, 2
    set_param S1, 70, 2
    b .Lwith_delay
.Ldirect:
    add r1, r6, #4
    sbfx r2, r7, #0, #12
    add r2, r1, r2, lsl #1
    str r2, [r4, #36]
    mov r0, #0
    tst r7, #0x1000
    beq .Lstatic_slot
    new_op 0
    set_param RD, 64, 2
    set_param S1, r1, 1
    mov r0, #2
.Lstatic_slot:
    str r0, [r4, #44]
    b .Lslot
.Lrelative:
    add r2, r6, #4
    b .Lreg_jump
.Lindirect:
    mov r2, #0
.Lreg_jump:
    mov r0, #8
    tst r7, #0x20
    bne .Lreg_capture
    add r3, r6, #4
    new_op 0
    set_param RD, 64, 2
    set_param S1, r3, 1
    mov r0, #10
.Lreg_capture:
    new_op 2
    set_param RD, 73, 2
    set_param S1, r1, 2
    cmp r2, #0
    beq .Lwith_delay
    set_param S2, r2, 1
    b .Lwith_delay
.Lrts:
    new_op 2
    set_param RD, 73, 2
    set_param S1, 64, 2
    mov r0, #12
    b .Lwith_delay
.Lrte:
    mov r1, #57
.Lldcsr:
    movw r2, #0x83f2
    movt r2, #0x7000
    new_op 9
    set_param RD, 69, 2
    set_param S1, r1, 2
    set_param S2, r2, 1
    new_op 9
    set_param RD, 70, 2
    set_param S1, r1, 2
    set_param S2, 1, 1
    new_op 7
    cmp r7, #0x2b
    beq .Lrte_pc
    ldr r0, [r4, #28]
    cmp r0, #0
    bne .Ldone_word
    mov r0, #6
    b .Lno_delay
.Lrte_pc:
    new_op 2
    set_param RD, 73, 2
    set_param S1, 58, 2
    mov r0, #14
    b .Lwith_delay
.Lrotate:
    and r0, r7, #1
    add r0, r0, #23
    new_op r0
    set_param RD, r1, 2
    set_param D2, 70, 2
    set_param S1, r1, 2
    set_param S2, 70, 2
    b .Ldone_word
.Lfschg:
    mov r0, #0x100000
    ldr r1, [r4, #16]
    eor r1, r1, r0
    str r1, [r4, #16]
    new_op 11
    set_param RD, 72, 2
    set_param S1, 72, 2
    set_param S2, r0, 1
    b .Ldone_word
.Lfrchg:
    mov r0, #0x200000
    new_op 11
    set_param RD, 72, 2
    set_param S1, 72, 2
    set_param S2, r0, 1
    new_op 0
    set_param RD, 71, 2
    set_param S1, 72, 2
    new_op 66
    set_param RD, 32, 9
    set_param D2, 16, 9
    set_param S1, 16, 9
    set_param S2, 32, 9
    b .Ldone_word

.Lno_delay:
    str r0, [r4, #44]
    add r1, r6, #2
    str r1, [r4, #40]
    b .Lfinish_word
.Lwith_delay:
    str r0, [r4, #44]
    add r1, r6, #4
    str r1, [r4, #40]
.Lslot:
    mov r0, #1
    str r0, [r4, #28]
    add r6, r6, #2
    b .Lfetch
.Ldone_word:
    ldr r0, [r4, #28]
    cmp r0, #0
    bne .Lfinish_word
    add r6, r6, #2
    @ 12 spare slots accommodate any expansion and a delayed instruction.
    ldr r0, [r4]
    sub r0, r5, r0
    movw r1, #((500*224) & 65535)
    movt r1, #((500*224) >> 16)
    cmp r0, r1
    bhs .Lcut
    ldr r0, [r4, #52]
    ldr r1, [r4, #8]
    cmp r0, r1
    bhs .Lcut
    @ Cap NOP-only or zero-cycle runs, including on address wrap.
    ldr r0, [r4, #56]
    cmp r0, #1024
    bhs .Lcut
    ldr r0, [r4, #20]
    cmp r0, #0
    beq .Lfetch
    ldr r0, [r4, #4]
    eor r0, r0, r6
    lsrs r0, r0, #12
    beq .Lfetch
.Lcut:
    mov r0, #0
    str r0, [r4, #44]
    str r6, [r4, #36]
    b .Lfinish
.Lfinish_word:
    add r6, r6, #2
.Lfinish:
    ldr r0, [r4, #4]
    sub r0, r6, r0
    str r0, [r4, #68]
    ldr r0, [r4]
    sub r0, r5, r0
    @ divide an exact multiple of 224 by 32 then by 7 modulo 2^32.
    lsr r0, r0, #5
    movw r1, #0x6db7
    movt r1, #0xb6db
    mul r0, r1, r0
    str r0, [r4, #32]
    mov r0, #0
    pop {r4-r11,r12,pc}
.Lread_fail:
    mov r0, #1
    pop {r4-r11,r12,pc}
.Lfpu_fail:
    mov r0, #2
    pop {r4-r11,r12,pc}
.Lillegal:
    mov r0, #3
    pop {r4-r11,r12,pc}
.Lgui06:
    mov r0, #4
    pop {r4-r11,r12,pc}
.size asm01_decode, .-asm01_decode

#include "generic.inc"
#include "cost.inc"
.section .note.GNU-stack,"",%progbits
