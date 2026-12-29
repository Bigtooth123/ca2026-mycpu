// Low-level start and trap entry of ThreadX on MyCPU (from the qemu_virt example).
#include "tx_port.h"

    .equ MSTATUS_MIE, 0x8
    .equ MSTATUS_MPIE, 0x80
    .equ MSTATUS_MPP_M, 0x1800
    .equ MIE_MTIE, 0x80

    .section .text
    .align 4
    .global trap_entry
    .extern trap_handler
    .extern _tx_thread_context_save
    .extern _tx_thread_context_restore
trap_entry:
    addi    sp, sp, -TX_RISCV_TRAP_FRAME_SIZE
    sw      x1, 112(sp)             // ra: the call below overwrites it
    call    _tx_thread_context_save

    csrr    a0, mcause
    csrr    a1, mepc
    csrr    a2, mtval
    addi    sp, sp, -16             // ilp32 needs sp = 0 mod 16 at a call
    sw      ra, 0(sp)
    call    trap_handler
    lw      ra, 0(sp)
    addi    sp, sp, 16
    call    _tx_thread_context_restore
_err:
    wfi
    j       _err

    .global _tx_initialize_low_level
    .extern _end
    .extern hwtimer_init
_tx_initialize_low_level:
    la      t0, _tx_thread_system_stack_ptr
    sw      sp, 0(t0)               // save the system stack pointer
    la      t0, _end
    la      t1, _tx_initialize_unused_memory
    sw      t0, 0(t1)               // first free memory, above the pools
    li      t0, MSTATUS_MIE
    csrrc   zero, mstatus, t0
    li      t0, (MSTATUS_MPP_M | MSTATUS_MPIE)
    csrrs   zero, mstatus, t0
    li      t0, MIE_MTIE
    csrrs   zero, mie, t0           // only the timer interrupt exists here
    addi    sp, sp, -16
    sw      ra, 0(sp)
    call    hwtimer_init
    lw      ra, 0(sp)
    addi    sp, sp, 16
    la      t0, trap_entry
    csrw    mtvec, t0
    ret
