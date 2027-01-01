// Block pools of the term project live in the tagged region (.pools).
#ifndef MYCPU_POOL_H
#define MYCPU_POOL_H

// Bytes in front of each block: the link or owner word. A configuration that
// adds a code word defines 8 instead.
#ifndef POOL_HEADER
#define POOL_HEADER 4u
#endif

#define POOL_STRIDE(block_size) ((block_size) + POOL_HEADER)

// Bytes of a pool of blocks of block_size, to pass as pool_size.
#define POOL_BYTES(blocks, block_size) ((blocks) * POOL_STRIDE(block_size))

// Place a pool array in .pools, aligned to a 16-byte granule.
#define POOL_ARRAY(name, blocks, block_size)           \
    unsigned char name[POOL_BYTES(blocks, block_size)] \
        __attribute__((section(".pools"), aligned(16)))

#endif
