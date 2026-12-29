    .section .entry,"ax"
    .begin no-transform
#include "windows.inc"
    .org 0x300
    j panic
    .org 0x340
    j panic
    .org 0x3c0
    j panic
    .align 4
usb_reg:
    .word 0x60038000
panic:
    l32r a4, usb_reg
    rsr a5, exccause
    rsr a6, epc1
    rsr a7, excvaddr
    movi a8, 33
    s32i a8,a4,0
    .irp val,a5,a6,a7
    .rept 4
    extui a8,\val,0,8
    s32i a8,a4,0
    srli \val,\val,8
    .endr
    .endr
    movi a8, 1
    s32i a8,a4,4
2:  j 2b
    .end no-transform
    .align 4
    .word 0x3fcee000
    .word 0x40374000
    .word 0x40003
    .global start
start:
    rsil a2, 15
    movi a2,0
    wsr a2, intenable
    wsr a2, windowbase
    rsync
    movi a2,1
    wsr a2, windowstart
    wsr a2, cpenable
    l32r a1, start-12
    // The first window spill needs a valid predecessor stack pointer too.
    addi a2, a1, 64
    addi a3, a1, -12
    s32i a2, a3, 0
    movi a0, 0
    l32r a2, start-8
    wsr a2, vecbase
    l32r a2, start-4
    wsr a2, ps
    rsync
    call8 vc_boot
1:  j 1b
