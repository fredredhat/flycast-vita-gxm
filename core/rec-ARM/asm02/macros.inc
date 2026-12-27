@ Scratch op array: the C++ host supplies 512 entries. Reset types to
@ null parameters. r5 always points to the next slot. Only r12 is scratch.
.equ RD, -208
.equ D2, -168
.equ S1, -128
.equ S2, -88
.equ S3, -48
.macro put_field offset, arg
    .set .Lreg\@,0
    .irp reg,r0,r1,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,lr
        .ifc \arg,\reg
            .set .Lreg\@,1
        .endif
    .endr
    .if .Lreg\@
        str \arg, [r5, #(\offset)]
    .else
        movw r12, #\arg
        str r12, [r5, #(\offset)]
    .endif
.endm
.macro set_param offset, value, kind
    put_field \offset, \value
    put_field (\offset + 4), \kind
.endm
.macro new_op number
    mov r12, #0
    str r12, [r5, #4]
    str r12, [r5, #8]
    str r12, [r5, #12]
    str r12, [r5, #20]
    str r12, [r5, #60]
    str r12, [r5, #100]
    str r12, [r5, #140]
    str r12, [r5, #180]
    strh r12, [r5, #216]
    @ Reused slots must match the GUI06 default shil_param() value.
    mvn r12, #0
    str r12, [r5, #16]
    str r12, [r5, #56]
    str r12, [r5, #96]
    str r12, [r5, #136]
    str r12, [r5, #176]
    put_field 0, \number
    ldr r12, [r4, #4]
    sub r12, r6, r12
    strh r12, [r5, #218]
    ldr r12, [r4, #28]
    strb r12, [r5, #220]
    add r5, r5, #224
.endm
