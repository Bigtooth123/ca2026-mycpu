    .text

    .globl quiz_mk_i
    .type quiz_mk_i, @function
quiz_mk_i:                     # a0 = opcode, a1 = funct3, a2 = rd, a3 = rs1, a4 = imm (12 bits)
    # shift each field to its place and OR them; the immediate shifts out its own upper bits
    slli    a4, a4, 20
    slli    a3, a3, 15
    slli    a1, a1, 12
    slli    a2, a2, 7
    or      a0, a0, a4
    or      a3, a3, a1
    or      a0, a0, a2
    or      a0, a0, a3
    ret
    .size quiz_mk_i, .-quiz_mk_i

    .globl quiz_mk_s
    .type quiz_mk_s, @function
quiz_mk_s:                     # a0 = funct3, a1 = rs1, a2 = rs2, a3 = imm (-2048 to 2047)
    # imm[11:5] and imm[4:0] go to the two split fields of the S format
    srli    t0, a3, 5
    andi    a3, a3, 31
    slli    a2, a2, 20
    slli    t0, t0, 25
    slli    a3, a3, 7
    slli    a1, a1, 15
    slli    a0, a0, 12
    or      t0, t0, a3
    or      a2, a2, a1
    or      a0, a0, t0
    or      a0, a0, a2
    ori     a0, a0, 0x23
    ret
    .size quiz_mk_s, .-quiz_mk_s

    .globl quiz_mk_b
    .type quiz_mk_b, @function
quiz_mk_b:                     # a0 = funct3, a1 = rs1, a2 = rs2, a3 = off (even, -4096 to 4094)
    # the B format scatters off[12], off[10:5], off[4:1] and off[11]; each is masked then shifted
    srli    t0, a3, 12
    andi    t1, a3, 0x7e0
    andi    t2, a3, 0x1e
    srli    t3, a3, 4
    slli    t0, t0, 31
    slli    t1, t1, 20
    slli    t2, t2, 7
    andi    t3, t3, 0x80
    slli    a2, a2, 20
    slli    a1, a1, 15
    slli    a0, a0, 12
    or      t0, t0, t1
    or      t2, t2, t3
    or      a2, a2, a1
    or      a0, a0, t0
    or      a2, a2, t2
    or      a0, a0, a2
    ori     a0, a0, 0x63
    ret
    .size quiz_mk_b, .-quiz_mk_b

    .globl quiz_mk_j
    .type quiz_mk_j, @function
quiz_mk_j:                     # a0 = rd, a1 = off (even, -1048576 to 1048574)
    # off[20] is bit 31 by sign extension, off[19:12] stays in place, the rest is masked and shifted
    srli    t2, a1, 11
    lui     t0, 0x800ff
    andi    t1, a1, 0x7fe
    andi    t2, t2, 1
    and     t0, t0, a1
    slli    t1, t1, 20
    slli    t2, t2, 20
    slli    a0, a0, 7
    or      t0, t0, t1
    or      t2, t2, a0
    or      a0, t0, t2
    ori     a0, a0, 0x6f
    ret
    .size quiz_mk_j, .-quiz_mk_j

    .globl quiz_mk_u
    .type quiz_mk_u, @function
quiz_mk_u:                     # a0 = opcode (lui 0x37, auipc 0x17), a1 = rd, a2 = imm20
    # imm20 and rd shifted into place
    slli    a2, a2, 12
    slli    a1, a1, 7
    or      a0, a0, a2
    or      a0, a0, a1
    ret
    .size quiz_mk_u, .-quiz_mk_u
