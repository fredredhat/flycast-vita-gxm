@ Scheduler accounting, after optional idle-hash lookup by the host.
.global asm01_cost
.type asm01_cost,%function
asm01_cost:
    ldr r1, [r0, #52]            @ raw guest cycles
    ldr r2, [r0, #84]            @ idle skip enabled
    cmp r2, #0
    addeq r1, r1, r1, lsr #1
    beq .Lscale
    ldr r2, [r0, #88]
    cmp r2, #0
    ldrne r1, [r0, #8]
    bne .Lscale
    ldr r2, [r0, #24]
    cmp r2, #1                  @ read, no write, no generic FPU
    bne .Lsyscall
    ldr r2, [r0, #56]
    cmp r2, #6
    bhs .Lsyscall
    ldr r2, [r0, #44]
    ldr r3, [r0, #36]
    ldr r12, [r0, #4]
    cmp r2, #16
    beq .Lsmall
    cmp r2, #17
    bne .Lself
    cmp r3, r12
    bhi .Lself
.Lsmall:
    add r1, r1, r1, lsl #1
.Lself:
    cmp r3, r12
    addeq r1, r1, r1, lsl #2
    lsleq r1, r1, #1
.Lsyscall:
    ldr r2, [r0, #80]
    ubfx r3, r2, #16, #13
    cmp r3, #0xc00
    bne .Lscale
    add r1, r1, r1, lsl #2
    tst r2, #0x8000
    addne r1, r1, r1, lsl #1
.Lscale:
    vmov s0, r1
    vcvt.f32.u32 s0, s0
    vldr s1, [r0, #92]
    vmul.f32 s0, s0, s1
    vcvt.u32.f32 s0, s0
    vmov r1, s0
    ldr r2, [r0, #8]
    cmp r1, r2
    movhi r1, r2
    cmp r1, #1
    movlo r1, #1
    mov r0, r1
    bx lr
.size asm01_cost, .-asm01_cost
