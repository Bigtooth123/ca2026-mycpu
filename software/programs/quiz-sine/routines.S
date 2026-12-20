    .text

    .globl quiz_f32_to_bf16
    .type quiz_f32_to_bf16, @function
quiz_f32_to_bf16:              # a0 = the BF16 pattern of the binary32 pattern a0 (no NaN)
    # add 0x7FFF plus the lowest kept bit, drop the low half
    srli    t0, a0, 16
    lui     t1, 8
    andi    t0, t0, 1
    addi    t1, t1, -1
    add     t0, t0, t1
    add     a0, a0, t0
    srli    a0, a0, 16
    ret
    .size quiz_f32_to_bf16, .-quiz_f32_to_bf16

    .globl quiz_fold
    .type quiz_fold, @function
quiz_fold:                     # a0 = r (0 to Q), a1 = 1 when the sine of the angle a0 is negative
    # bit 11 is the sign; when bit 10 is set the angle is mirrored (2048 - p), done by negating p
    slli    t0, a0, 20
    srli    a1, t0, 31
    slli    t0, t0, 1
    srai    t1, t0, 31
    xor     t0, t0, t1
    sub     t0, t0, t1
    srli    a0, t0, 21
    ret
    .size quiz_fold, .-quiz_fold

    .globl quiz_mulq15
    .type quiz_mulq15, @function
quiz_mulq15:                   # a0 = (a0 * a1) >> 15, unsigned, the product below 2^32
    # the product fits 32 bits, so a plain shift and add then a shift by 15
    li      t0, 0
1:                              # four bits of y per pass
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
    srli    a0, t0, 15
    ret
    .size quiz_mulq15, .-quiz_mulq15

    .globl quiz_sinq
    .type quiz_sinq, @function
quiz_sinq:                     # a0 = P(x / Q) in Q15, x = a0 from 0 to Q
    # Horner steps with every product inline: x * x, a shift-add for C, then (x * t) >> 10 for u * t >> 15
    mv      a1, a0
    li      t1, 0
    slli    t4, a0, 1
    slli    t2, a1, 31
    slli    t3, a1, 30
    slli    t5, a1, 29
    srai    t2, t2, 31
    srai    t3, t3, 31
    slli    t6, a0, 2
    and     t2, t2, a0
    and     t3, t3, t4
    srai    t5, t5, 31
    add     t1, t1, t2
    slli    a2, a1, 28
    and     t5, t5, t6
    add     t1, t1, t3
    slli    a3, a0, 3
    srai    a2, a2, 31
    slli    t2, a1, 27
    add     t1, t1, t5
    and     a2, a2, a3
    slli    t3, a0, 4
    srai    t2, t2, 31
    slli    t4, a1, 26
    add     t1, t1, a2
    and     t2, t2, t3
    slli    t5, a0, 5
    srai    t4, t4, 31
    slli    t6, a1, 25
    add     t1, t1, t2
    and     t4, t4, t5
    slli    a2, a0, 6
    srai    t6, t6, 31
    slli    a3, a1, 24
    add     t1, t1, t4
    and     t6, t6, a2
    slli    t2, a0, 7
    srai    a3, a3, 31
    slli    t3, a1, 23
    add     t1, t1, t6
    and     a3, a3, t2
    slli    t4, a0, 8
    srai    t3, t3, 31
    slli    t5, a1, 22
    add     t1, t1, a3
    and     t3, t3, t4
    slli    t6, a0, 9
    srai    t5, t5, 31
    slli    a2, a1, 21
    add     t1, t1, t3
    and     t5, t5, t6
    slli    a3, a0, 10
    srai    a2, a2, 31
    add     t1, t1, t5
    slli    t0, a1, 31
    and     a2, a2, a3
    srai    t0, t0, 31
    add     t1, t1, a2
    srli    t1, t1, 5
    slli    t2, t1, 3
    slli    t3, t1, 5
    slli    t4, t1, 1
    add     t2, t2, t1
    slli    t6, t1, 1
    add     t3, t3, t4
    slli    t2, t2, 8
    slli    t4, t1, 14
    add     t3, t3, t1
    slli    a3, t1, 2
    slli    a5, t1, 3
    sub     t2, t2, t3
    li      t3, 4538
    srli    t2, t2, 15
    sub     t3, t3, t2
    slli    t2, t3, 31
    slli    t5, t3, 30
    slli    a2, t3, 29
    srai    t2, t2, 31
    srai    t5, t5, 31
    srai    a2, a2, 31
    and     t2, t2, t1
    and     t5, t5, t6
    slli    a4, t3, 28
    add     t4, t4, t2
    and     a2, a2, a3
    srai    a4, a4, 31
    add     t4, t4, t5
    slli    t2, t3, 27
    and     a4, a4, a5
    add     t4, t4, a2
    slli    t5, t1, 4
    srai    t2, t2, 31
    slli    t6, t3, 26
    add     t4, t4, a4
    and     t2, t2, t5
    slli    a2, t1, 5
    srai    t6, t6, 31
    slli    a3, t3, 25
    add     t4, t4, t2
    and     t6, t6, a2
    slli    a4, t1, 6
    srai    a3, a3, 31
    slli    a5, t3, 24
    add     t4, t4, t6
    and     a3, a3, a4
    slli    t2, t1, 7
    srai    a5, a5, 31
    slli    t5, t3, 23
    add     t4, t4, a3
    and     a5, a5, t2
    slli    t6, t1, 8
    srai    t5, t5, 31
    slli    a2, t3, 22
    add     t4, t4, a5
    and     t5, t5, t6
    slli    a3, t1, 9
    srai    a2, a2, 31
    slli    a4, t3, 21
    add     t4, t4, t5
    and     a2, a2, a3
    slli    a5, t1, 10
    srai    a4, a4, 31
    slli    t2, t3, 20
    add     t4, t4, a2
    and     a4, a4, a5
    slli    t5, t1, 11
    srai    t2, t2, 31
    slli    t6, t3, 19
    add     t4, t4, a4
    and     t2, t2, t5
    slli    a2, t1, 12
    srai    t6, t6, 31
    add     t4, t4, t2
    li      t5, 51421
    and     t6, t6, a2
    slli    t1, a1, 30
    slli    t3, a1, 29
    add     t4, t4, t6
    li      t6, 0
    srai    t1, t1, 31
    srli    t4, t4, 15
    srai    t3, t3, 31
    slli    a2, a1, 28
    sub     t5, t5, t4
    srai    a2, a2, 31
    and     t0, t0, t5
    slli    t2, t5, 1
    slli    t4, t5, 2
    add     t6, t6, t0
    and     t1, t1, t2
    and     t3, t3, t4
    slli    a3, t5, 3
    add     t6, t6, t1
    slli    t0, a1, 27
    and     a2, a2, a3
    add     t6, t6, t3
    slli    t1, t5, 4
    srai    t0, t0, 31
    slli    t2, a1, 26
    add     t6, t6, a2
    and     t0, t0, t1
    slli    t3, t5, 5
    srai    t2, t2, 31
    slli    t4, a1, 25
    add     t6, t6, t0
    and     t2, t2, t3
    slli    a2, t5, 6
    srai    t4, t4, 31
    slli    a3, a1, 24
    add     t6, t6, t2
    and     t4, t4, a2
    slli    t0, t5, 7
    srai    a3, a3, 31
    slli    t1, a1, 23
    add     t6, t6, t4
    and     a3, a3, t0
    slli    t2, t5, 8
    srai    t1, t1, 31
    slli    t3, a1, 22
    add     t6, t6, a3
    and     t1, t1, t2
    slli    t4, t5, 9
    srai    t3, t3, 31
    slli    a2, a1, 21
    add     t6, t6, t1
    and     t3, t3, t4
    slli    a3, t5, 10
    srai    a2, a2, 31
    add     t6, t6, t3
    and     a2, a2, a3
    add     t6, t6, a2
    srli    a0, t6, 10
    ret
    .size quiz_sinq, .-quiz_sinq
