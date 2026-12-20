    .text

    .globl quiz_mulu
    .type quiz_mulu, @function
quiz_mulu:                     # a0 = a * b modulo 2^32, a = a0, b = a1
    # shift and add, four bits of b per pass, a * 2^k masked by bit k of b; stops when b is 0
    li      t0, 0
1:                              # four bits of b per pass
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
    .size quiz_mulu, .-quiz_mulu

    .globl quiz_qmul15
    .type quiz_qmul15, @function
quiz_qmul15:                   # a0 = a * b in Q15, rounded, a tie away from zero
    # multiply |a| * |b| the same way, round with +0x4000, shift by 15, put the sign back
    srai    t2, a0, 31
    srai    t3, a1, 31
    lui     t0, 4
    xor     a0, a0, t2
    xor     a1, a1, t3
    sub     a0, a0, t2
    sub     a1, a1, t3
    xor     t2, t2, t3
1:
    slli    t1, a1, 31
    slli    t4, a1, 30
    slli    t5, a0, 1
    srai    t1, t1, 31
    srai    t4, t4, 31
    slli    t6, a1, 29
    and     t1, t1, a0
    and     t4, t4, t5
    slli    a2, a0, 2
    add     t0, t0, t1
    srai    t6, t6, 31
    slli    a3, a1, 28
    add     t0, t0, t4
    and     t6, t6, a2
    slli    a4, a0, 3
    srai    a3, a3, 31
    add     t0, t0, t6
    srli    a1, a1, 4
    and     a3, a3, a4
    slli    a0, a0, 4
    add     t0, t0, a3
    bnez    a1, 1b
    srli    t0, t0, 15
    xor     t0, t0, t2
    sub     a0, t0, t2
    ret
    .size quiz_qmul15, .-quiz_qmul15

    .globl quiz_udivmod
    .type quiz_udivmod, @function
quiz_udivmod:                      # a0 = n / d, a1 = n % d (unsigned, d != 0)
    # align d under n with a binary search, then one subtract-or-skip per quotient bit
    li      t0, 1               # quotient bit
    li      t1, 0               # quotient
    srli    t2, a0, 16
    bltu    t2, a1, 1f
    slli    a1, a1, 16
    slli    t0, t0, 16
1:
    srli    t2, a0, 8
    bltu    t2, a1, 2f
    slli    a1, a1, 8
    slli    t0, t0, 8
2:
    srli    t2, a0, 4
    bltu    t2, a1, 3f
    slli    a1, a1, 4
    slli    t0, t0, 4
3:
    srli    t2, a0, 2
    bltu    t2, a1, 4f
    slli    a1, a1, 2
    slli    t0, t0, 2
4:
    srli    t2, a0, 1
    bltu    t2, a1, 5f
    slli    a1, a1, 1
    slli    t0, t0, 1
5:
6:                              # shift and subtract, one quotient bit per pass
    bltu    a0, a1, 7f
    sub     a0, a0, a1
    or      t1, t1, t0
7:
    srli    a1, a1, 1
    srli    t0, t0, 1
    bnez    t0, 6b
    mv      a1, a0
    mv      a0, t1
    ret
    .size quiz_udivmod, .-quiz_udivmod


    .globl quiz_isqrt
    .type quiz_isqrt, @function
quiz_isqrt:                      # a0 = floor(sqrt(x)), a1 = x - a0 * a0
    # digit by digit: the bit is the largest power of 4 not above x; x ends as the remainder
    li      t0, 1               # bit: the largest power of 4 not above x
    mv      t2, a0
    srli    t3, t2, 16
    beqz    t3, 1f
    mv      t2, t3
    slli    t0, t0, 16
1:  srli    t3, t2, 8
    beqz    t3, 2f
    mv      t2, t3
    slli    t0, t0, 8
2:  srli    t3, t2, 4
    beqz    t3, 3f
    mv      t2, t3
    slli    t0, t0, 4
3:  srli    t3, t2, 2
    beqz    t3, 4f
    slli    t0, t0, 2
4:  li      t1, 0               # res
5:                              # digit by digit: x ends as the remainder
    add     t3, t1, t0
    srli    t1, t1, 1
    bltu    a0, t3, 6f
    sub     a0, a0, t3
    add     t1, t1, t0
6:
    srli    t0, t0, 2
    bnez    t0, 5b
    mv      a1, a0
    mv      a0, t1
    ret
    .size quiz_isqrt, .-quiz_isqrt


    .globl quiz_smin
    .type quiz_smin, @function
quiz_smin:                      # a0 = the smaller of a0 and a1 (signed)
    # branch around a move
    blt     a0, a1, 1f
    mv      a0, a1
1:
    ret
    .size quiz_smin, .-quiz_smin


    .globl quiz_clz5
    .type quiz_clz5, @function
quiz_clz5:                      # a0 = the leading zeros of a0 (a0 != 0)
    # binary search for the leading one: 16, 8, 4, 2, then the last bit
    li      t0, 0
    lui     t1, 0x10            # binary search: 16, 8, 4, 2
    bgeu    a0, t1, 1f
    slli    a0, a0, 16
    li      t0, 16
1:
    lui     t1, 0x1000
    bgeu    a0, t1, 2f
    slli    a0, a0, 8
    addi    t0, t0, 8
2:
    lui     t1, 0x10000
    bgeu    a0, t1, 3f
    slli    a0, a0, 4
    addi    t0, t0, 4
3:
    lui     t1, 0x40000
    bgeu    a0, t1, 4f
    slli    a0, a0, 2
    addi    t0, t0, 2
4:
    bltz    a0, 5f
    addi    t0, t0, 1
5:
    mv      a0, t0
    ret
    .size quiz_clz5, .-quiz_clz5
