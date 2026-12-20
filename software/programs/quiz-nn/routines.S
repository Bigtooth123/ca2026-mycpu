    .text

    .globl quiz_rank
    .type quiz_rank, @function
quiz_rank:                     # a0 = p * 1197 + o, p = a0, o = a1
    # 1197 = 19 * 63: 19 p by shifts, then 64 * v - v
    slli    t0, a0, 4
    slli    t1, a0, 1
    add     t0, t0, t1
    add     t0, t0, a0
    slli    t1, t0, 6
    sub     t0, t1, t0
    add     a0, t0, a1
    ret
    .size quiz_rank, .-quiz_rank

    .globl quiz_slot
    .type quiz_slot, @function
quiz_slot:                     # a0 = quiz_states + 130 * i, i = a0
    # 130 * i = 128 * i + 2 * i, plus the base address
    slli    t0, a0, 7
    slli    t1, a0, 1
    lui     t2, %hi(quiz_states)
    add     t0, t0, t1
    addi    t2, t2, %lo(quiz_states)
    add     a0, t0, t2
    ret
    .size quiz_slot, .-quiz_slot

    .globl quiz_state_copy
    .type quiz_state_copy, @function
quiz_state_copy:               # element dst = element src, dst = a0, src = a1 (even)
    # 32 words and one halfword, loads run two ahead of the stores so nothing waits
    lui     t3, %hi(quiz_states)
    slli    t4, a1, 7
    slli    t5, a1, 1
    slli    t0, a0, 7
    slli    t1, a0, 1
    addi    t3, t3, %lo(quiz_states)
    add     t4, t4, t5
    add     t0, t0, t1
    add     a1, t4, t3
    add     a0, t0, t3
    lw      t0, 0(a1)
    lw      t1, 4(a1)
    lw      t2, 8(a1)
    sw      t0, 0(a0)
    lw      t0, 12(a1)
    sw      t1, 4(a0)
    lw      t1, 16(a1)
    sw      t2, 8(a0)
    lw      t2, 20(a1)
    sw      t0, 12(a0)
    lw      t0, 24(a1)
    sw      t1, 16(a0)
    lw      t1, 28(a1)
    sw      t2, 20(a0)
    lw      t2, 32(a1)
    sw      t0, 24(a0)
    lw      t0, 36(a1)
    sw      t1, 28(a0)
    lw      t1, 40(a1)
    sw      t2, 32(a0)
    lw      t2, 44(a1)
    sw      t0, 36(a0)
    lw      t0, 48(a1)
    sw      t1, 40(a0)
    lw      t1, 52(a1)
    sw      t2, 44(a0)
    lw      t2, 56(a1)
    sw      t0, 48(a0)
    lw      t0, 60(a1)
    sw      t1, 52(a0)
    lw      t1, 64(a1)
    sw      t2, 56(a0)
    lw      t2, 68(a1)
    sw      t0, 60(a0)
    lw      t0, 72(a1)
    sw      t1, 64(a0)
    lw      t1, 76(a1)
    sw      t2, 68(a0)
    lw      t2, 80(a1)
    sw      t0, 72(a0)
    lw      t0, 84(a1)
    sw      t1, 76(a0)
    lw      t1, 88(a1)
    sw      t2, 80(a0)
    lw      t2, 92(a1)
    sw      t0, 84(a0)
    lw      t0, 96(a1)
    sw      t1, 88(a0)
    lw      t1, 100(a1)
    sw      t2, 92(a0)
    lw      t2, 104(a1)
    sw      t0, 96(a0)
    lw      t0, 108(a1)
    sw      t1, 100(a0)
    lw      t1, 112(a1)
    sw      t2, 104(a0)
    lw      t2, 116(a1)
    sw      t0, 108(a0)
    lw      t0, 120(a1)
    sw      t1, 112(a0)
    lw      t1, 124(a1)
    sw      t2, 116(a0)
    sw      t0, 120(a0)
    sw      t1, 124(a0)
    lh      t0, 128(a1)
    sh      t0, 128(a0)
    ret
    .size quiz_state_copy, .-quiz_state_copy

    .globl quiz_mul16
    .type quiz_mul16, @function
quiz_mul16:                    # a0 = a * b, a = a0, b = a1 from -4096 to 4096
    # make b non-negative (negate a too), then shift and add four bits per pass
    srai    t2, a1, 31
    li      t0, 0
    xor     a1, a1, t2
    xor     a0, a0, t2
    sub     a1, a1, t2
    sub     a0, a0, t2
1:
    slli    t1, a1, 31
    slli    t2, a1, 30
    slli    t3, a0, 1
    srai    t1, t1, 31
    srai    t2, t2, 31
    slli    t4, a1, 29
    and     t1, t1, a0
    and     t2, t2, t3
    slli    t5, a0, 2
    add     t0, t0, t1
    srai    t4, t4, 31
    slli    t6, a1, 28
    add     t0, t0, t2
    and     t4, t4, t5
    slli    a2, a0, 3
    srai    t6, t6, 31
    add     t0, t0, t4
    srli    a1, a1, 4
    and     t6, t6, a2
    slli    a0, a0, 4
    add     t0, t0, t6
    bnez    a1, 1b
    mv      a0, t0
    ret
    .size quiz_mul16, .-quiz_mul16

    .globl quiz_net
    .type quiz_net, @function
quiz_net:                      # a0 = the sine of u in Q4.12, u = a0, tables at a1
    # eight units; the three products of a unit are shift-add chains of 13, 10 and 13 steps, no calls
    lh      a2, 48(a1)          # acc = B2 * 4096
    slli    a2, a2, 12
    mv      a4, a1              # pointer to W[j]
    addi    a5, a1, 16          # end of W
1:
    slli    t2, a0, 31
    lh      t0, 0(a4)
    slli    t3, a0, 30
    srai    t2, t2, 31
    li      t1, 0
    slli    t4, t0, 1
    and     t2, t2, t0
    srai    t3, t3, 31
    slli    t5, a0, 29
    add     t1, t1, t2
    and     t3, t3, t4
    slli    t6, t0, 2
    srai    t5, t5, 31
    slli    a3, a0, 28
    add     t1, t1, t3
    and     t5, t5, t6
    slli    a6, t0, 3
    srai    a3, a3, 31
    slli    t2, a0, 27
    add     t1, t1, t5
    and     a3, a3, a6
    slli    t3, t0, 4
    srai    t2, t2, 31
    slli    t4, a0, 26
    add     t1, t1, a3
    and     t2, t2, t3
    slli    t5, t0, 5
    srai    t4, t4, 31
    slli    t6, a0, 25
    add     t1, t1, t2
    and     t4, t4, t5
    slli    a3, t0, 6
    srai    t6, t6, 31
    slli    a6, a0, 24
    add     t1, t1, t4
    and     t6, t6, a3
    slli    t2, t0, 7
    srai    a6, a6, 31
    slli    t3, a0, 23
    add     t1, t1, t6
    and     a6, a6, t2
    slli    t4, t0, 8
    srai    t3, t3, 31
    slli    t5, a0, 22
    add     t1, t1, a6
    and     t3, t3, t4
    slli    t6, t0, 9
    srai    t5, t5, 31
    slli    a3, a0, 21
    add     t1, t1, t3
    and     t5, t5, t6
    slli    a6, t0, 10
    srai    a3, a3, 31
    slli    t2, a0, 20
    add     t1, t1, t5
    and     a3, a3, a6
    slli    t3, t0, 11
    srai    t2, t2, 31
    slli    t4, a0, 19
    add     t1, t1, a3
    and     t2, t2, t3
    slli    t5, t0, 12
    srai    t4, t4, 31
    add     t1, t1, t2
    lh      a7, 16(a4)
    and     t4, t4, t5
    add     t1, t1, t4
    srai    t1, t1, 12
    add     t1, t1, a7
    lui     a7, 4
    add     t1, t1, a7
    bltz    t1, 4f              # act: clamp t to 0..32767
    li      t2, 32767
    blt     t2, t1, 5f
2:
    srai    t2, t1, 10
    andi    t3, t1, 1023
    li      t6, 0
    slli    t2, t2, 1
    slli    a3, t3, 31
    slli    a6, t3, 30
    add     t2, t2, a1
    srai    a3, a3, 31
    srai    a6, a6, 31
    lh      t4, 50(t2)
    lh      t5, 52(t2)
    slli    t0, t3, 29
    slli    t2, t3, 28
    sub     t5, t5, t4
    srai    t0, t0, 31
    srai    t2, t2, 31
    and     a3, a3, t5
    slli    a7, t5, 1
    slli    t1, t5, 2
    add     t6, t6, a3
    and     a6, a6, a7
    and     t0, t0, t1
    slli    a3, t5, 3
    add     t6, t6, a6
    slli    a6, t3, 27
    and     t2, t2, a3
    add     t6, t6, t0
    slli    a7, t5, 4
    srai    a6, a6, 31
    slli    t0, t3, 26
    add     t6, t6, t2
    and     a6, a6, a7
    slli    t1, t5, 5
    srai    t0, t0, 31
    slli    t2, t3, 25
    add     t6, t6, a6
    and     t0, t0, t1
    slli    a3, t5, 6
    srai    t2, t2, 31
    slli    a6, t3, 24
    add     t6, t6, t0
    and     t2, t2, a3
    slli    a7, t5, 7
    srai    a6, a6, 31
    slli    t0, t3, 23
    add     t6, t6, t2
    and     a6, a6, a7
    slli    t1, t5, 8
    srai    t0, t0, 31
    slli    t2, t3, 22
    add     t6, t6, a6
    and     t0, t0, t1
    slli    a3, t5, 9
    srai    t2, t2, 31
    add     t6, t6, t0
    lh      t0, 32(a4)
    and     t2, t2, a3
    add     t6, t6, t2
    srai    t6, t6, 10
    add     t6, t6, t4
    srai    t1, t6, 31
    xor     t6, t6, t1
    xor     t0, t0, t1
    sub     t6, t6, t1
    sub     t0, t0, t1
    slli    a3, t6, 31
    slli    a6, t6, 30
    slli    a7, t0, 1
    srai    a3, a3, 31
    srai    a6, a6, 31
    slli    t1, t6, 29
    and     a3, a3, t0
    and     a6, a6, a7
    slli    t2, t0, 2
    add     a2, a2, a3
    srai    t1, t1, 31
    slli    t3, t6, 28
    add     a2, a2, a6
    and     t1, t1, t2
    slli    t4, t0, 3
    srai    t3, t3, 31
    slli    t5, t6, 27
    add     a2, a2, t1
    and     t3, t3, t4
    slli    a3, t0, 4
    srai    t5, t5, 31
    slli    a6, t6, 26
    add     a2, a2, t3
    and     t5, t5, a3
    slli    a7, t0, 5
    srai    a6, a6, 31
    slli    t1, t6, 25
    add     a2, a2, t5
    and     a6, a6, a7
    slli    t2, t0, 6
    srai    t1, t1, 31
    slli    t3, t6, 24
    add     a2, a2, a6
    and     t1, t1, t2
    slli    t4, t0, 7
    srai    t3, t3, 31
    slli    t5, t6, 23
    add     a2, a2, t1
    and     t3, t3, t4
    slli    a3, t0, 8
    srai    t5, t5, 31
    slli    a6, t6, 22
    add     a2, a2, t3
    and     t5, t5, a3
    slli    a7, t0, 9
    srai    a6, a6, 31
    slli    t1, t6, 21
    add     a2, a2, t5
    and     a6, a6, a7
    slli    t2, t0, 10
    srai    t1, t1, 31
    slli    t3, t6, 20
    add     a2, a2, a6
    and     t1, t1, t2
    slli    t4, t0, 11
    srai    t3, t3, 31
    slli    t5, t6, 19
    add     a2, a2, t1
    and     t3, t3, t4
    slli    a3, t0, 12
    srai    t5, t5, 31
    add     a2, a2, t3
    and     t5, t5, a3
    add     a2, a2, t5
    addi    a4, a4, 2
    bne     a4, a5, 1b
    srai    a0, a2, 12
    ret
4:
    li      t1, 0
    j       2b
5:
    mv      t1, t2
    j       2b
    .size quiz_net, .-quiz_net

    .globl quiz_dfs
    .type quiz_dfs, @function
quiz_dfs:                      # a0 = sum over m = n..0 of (x ^ m), n = a0, x = a1
    # one frame of 16 bytes per level holds ra and n; x stays in a1
    beqz    a0, 1f
    addi    sp, sp, -16         # the frame of one level: ra and n (a1 = x is never written)
    sw      ra, 12(sp)
    sw      a0, 8(sp)
    addi    a0, a0, -1
    jal     ra, quiz_dfs
    lw      t0, 8(sp)
    lw      ra, 12(sp)
    addi    sp, sp, 16
    xor     t0, t0, a1
    add     a0, a0, t0
    ret
1:
    mv      a0, a1              # level 0: x
    ret
    .size quiz_dfs, .-quiz_dfs
