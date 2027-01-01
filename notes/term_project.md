---
lang: en-US
---

# CA2026: Hardware-Assisted Pointer/Data Verification for ThreadX Block Pools on MyCPU
> 洪英豪

## Requirements
PX5 RTOS offers Pointer/Data Verification (PDV), which stores a code beside a sensitive value and recomputes it before the value is used. PX5 lists function pointers, system objects, buffers, stacks and memory pools among the things it verifies. A check done in software costs instructions wherever it is placed. Arm's Memory Tagging Extension (MTE) moves a tag comparison into hardware, with a 4-bit tag per 16-byte granule of memory and a tag in the upper bits of the pointer. The RV32 core used here has no way to ignore upper address bits, so the pointer half of that design does not carry over.

The research question is what a small RV32 core and ThreadX gain by moving a memory check from software into hardware, when both enforce the same rule. This project builds the rule three times on [MyCPU](https://github.com/sysprog21/ca2026-mycpu) (MIT License; task T5, the five-stage SoC), with 32-bit pointers, an unchanged C ABI and an unchanged compiler:

* `P3`, in software: a tag table in RAM, with a compiler-inserted call that checks it before every application load and store
* `PA`, in hardware: an on-chip tag table that the core checks on every load and store
* `PB`, in hardware: `PA` plus 15 aliases of RAM, where the alias number in the address acts as a pointer tag

A fourth build, `P2`, protects the allocator's own metadata with PX5's published example formula. The mandatory scope is the ThreadX fixed-size block pool, a fault-injection matrix whose hardware outcomes are fixed in this document, cycle measurements, and logic area. Function pointers, stack bounds and Fmax are stretch goals. `P2` is a project-defined baseline. The project uses no PX5 source and claims nothing about PX5's detection rate or speed.

The limits are part of the result:

* A tag check cannot detect an access that stays inside its granule.
* `PA` and `P3` know whether a granule is allocated, not which pointer may use it. After the block is allocated again, a stale pointer passes.
* `PB` compares 15 tag values, so a stale pointer passes again after 15 allocations from the same pool.
* Two live blocks of one `PB` pool hold the same tag when their allocations were 15 apart, and then an overflow from one into the other passes.
* A legacy pointer (alias 0) on `PB` gets the `PA` check only.
* Allocator errors such as double free are reported by the allocator, which the tag table only informs.

### Starting point
| Repository | Revision |
|---|---|
| MyCPU | [`f6c3eca`](https://github.com/sysprog21/ca2026-mycpu/tree/f6c3ecaace1e825b2f5c93c25f03b35ae5e1f594) |
| ThreadX | [`v6.5.2.202603b_rel`](https://github.com/eclipse-threadx/threadx/tree/v6.5.2.202603b_rel) (commit `b2868c3`, MIT License) |

MyCPU `main` is the lab skeleton with its exercises left blank. The project starts from the student's completed T1 to T5, a clean tree based on `f6c3eca` that passes `make -C 5-soc test test-programs cosim-programs`.

Facts about MyCPU at `f6c3eca`:

* The core is RV32IM with Zicsr, Zicntr, Zihpm and Zifencei, M-mode only (`3-csr-trap/README.md` lines 34 to 35). The T5 variants are `Stall`, `Forward` (default) and `EarlyBranch` (`5-soc/Makefile` lines 54 to 55), and T5 builds `ARCH ?= rv32im_zicsr` (line 105).
* A load or store access fault is `mcause` 5 or 7, with `mtval` the address and `mepc` the PC of the faulting instruction (`3-csr-trap/README.md` line 65). Misaligned outranks access fault (lines 69 to 70).
* The data port is used from MEM only, and every accepted access either commits or takes its fault (`4-pipeline/README.md` lines 60 to 83). The request is gated by `memory.io.enable`, and `req_sent` tracks an accepted request (`4-pipeline/src/main/scala/mycpu/pipeline/CPU.scala` lines 325 to 337). The existing fault arrives with the bus response (`causes.fault := memory.io.fault`, line 364), so a tag fault needs its own path that sends no request and waits for no response.
* `CsrSpec.scala` expects exactly 171 CSR addresses (`3-csr-trap/src/test/scala/mycpu/csrtrap/CsrSpec.scala` lines 54 and 85).
* RAM is 4 MiB at `0x8000_0000` (`software/runtime/link.ld` line 13). Unmapped addresses are answered `DECERR`, which the core takes as an access fault (`5-soc/README.md` lines 58 to 71).
* `+retire-log=<file>` writes one line per retiring cycle, plus `idle` and `mark` lines. A store to SimCtrl `MARK` produces a `mark cycle=<n> instret=<n>` line (`sim/main.cpp` lines 51 to 70, `software/runtime/include/mmio.h` lines 82 and 178 to 183).
* `cosim-random` already exists and runs `SocSpec` on each variant (`5-soc/Makefile` lines 139 to 140).
* The repository supplies no FPGA synthesis target for T5.

Facts about ThreadX at `b2868c3`:

* `tx_block_pool_create` rounds `block_size` up and `pool_size` down to a multiple of `ALIGN_TYPE`, then links blocks of stride `block_size + 4` (`common/src/tx_block_pool_create.c` lines 90 to 143). It writes those links before its `TX_DISABLE` (line 147).
* The first word of a block is the next-free link while the block is free, and the owning pool's address while it is allocated (`common/src/tx_block_allocate.c` lines 151 to 164). The caller's pointer is that word's address plus 4.
* With error checking on (the default), `_txe_block_release` reads the word at `block_ptr - 4` and dereferences it as a pool pointer before it calls `_tx_block_release` (`common/src/txe_block_release.c` lines 85 to 110). `_tx_block_release` does not check that the pointer lies in the pool or on a stride boundary (`common/src/tx_block_release.c` lines 87 to 90).
* When a thread is suspended in `tx_block_allocate`, release hands the block to that thread without touching the free list (`tx_block_release.c` lines 150 to 153). `tx_block_allocate` has several exits through `TX_RESTORE` and one through `_tx_thread_system_suspend` (lines 197 to 359).
* `ports/risc-v32/gnu/inc/tx_port.h` line 91 includes `../../common/tx_port_riscv32_common.h`. The board code is `ports/risc-v32/gnu/example_build/qemu_virt/`, whose `trap_entry` is in `tx_initialize_low_level.S`.

Facts about the toolchain and the references:

* With xPack GCC 15.2.0, `-fsanitize=kernel-address --param asan-instrumentation-with-call-threshold=0 --param asan-stack=0 --param asan-globals=0` for `rv32im_zicsr` emits `call __asan_load4_noabort` and `call __asan_store4_noabort` (likewise for 1 and 2 bytes) before the access. No sanitizer runtime is linked: the program supplies those functions. `.insn r 0x0B, ...` assembles without compiler changes.
* PX5 describes PDV in [Reducing safety and security risks for embedded systems](https://px5rtos.com/blog/reducing-safety-and-security-risks-for-embedded-systems/) and gives an example of its default code, `((Data Value) + (Address to Store Code) + (Secret)) ^ (Secret)`, with a secret supplied at run time. The [PX5 RTOS FAQ](https://px5rtos.com/px5-rtos-faq/) says data objects and memory pools are verified "against most sequential corruption".
* The Arm [MTE white paper](https://developer.arm.com/-/media/Arm%20Developer%20Community/PDF/Arm_Memory_Tagging_Extension_Whitepaper.pdf) describes 4 bits of metadata for each 16 bytes of memory.

### Threat model
In scope are accidental errors in C code running under ThreadX: overflow and underflow of a block, use after free, double free, release of a pointer that is not a block, and overwritten allocator metadata.

Out of scope are side channels, deliberate attacks, and accesses that stay inside one granule. The trusted base is the loaded ELF image, the ThreadX kernel and the simulator. MyCPU has no memory protection, so application code could also clear the check or rewrite the table. The report states this next to every detection claim.

### Configurations
| `CONFIG` | Core | ThreadX build |
|---|---|---|
| `P0` | stock | `TX_DISABLE_ERROR_CHECKING` |
| `P1` | stock | default error checking and `TX_ENABLE_STACK_CHECKING` |
| `P2` | stock | `P1` plus the PDV-style pool |
| `P3` | stock | `P1` plus the tag pool, application files instrumented |
| `PA` | `TAG=1` | `P1` plus the tag pool |
| `PB` | `TAG=2` | `P1` plus the tag pool with alias pointers |

All commands run from the repository root. `make -C 5-soc threadx-test CONFIG=<c>`, `threadx-faults CONFIG=<c>` and `threadx-bench CONFIG=<c> RAM_WAIT=<n>` are the only entry points. Every number in this document is fixed unless it is marked tunable. `CONFIG` selects the core (`TAG`) and the ThreadX flags, outputs go to `build/threadx/<c>/`, and the Verilator model name includes the `TAG` value. ThreadX programs stay under `software/threadx/` and get no line in `software/programs/MANIFEST`, because the existing checkers reject a line without a matching program directory.

The intermediate submission is due after Stage 1. It holds `P0` to `P3` with their fault results and `bp_walk` cycles, a complete result that needs no RTL.

### Stage 0: ThreadX on MyCPU (`P0`, `P1`)
1. Complete T1 to T5 until `make check-blanks` reports 0 blanks and no orphan blanks. The target still fails on the count comparison, so the printed counts are the gate. Record `git rev-parse HEAD`, `verilator --version` and `riscv-none-elf-gcc --version` in `results/toolchain.txt`.
2. Add `make fetch-threadx`, which runs `scripts/fetch-repo.sh https://github.com/eclipse-threadx/threadx.git b2868c3d2849aab95d04cedcf8885d3f81798c86 externals/threadx`. The checkout stays clean. The build copies `common/` and `ports/risc-v32/{common,gnu/inc,gnu/src}` to `build/threadx/src/`, keeping the relative paths, and applies `software/threadx/threadx-tag.patch` to the copy.
3. Create `software/threadx/mycpu/` from `qemu_virt`: `start.S` (from `entry.S`), `link.ld` (from `link.lds`), `timer.c` (from `hwtimer.c`), `tx_initialize_low_level.S` and `trap.c`. Drop the PLIC and UART drivers. `trap.c` handles the CLINT timer and every exception. A `mcause` 5 or 7 with `mtval` in `[0x8010_0000, 0x8010_4000)` or in the same range of any alias prints `tag: <mtval> mcause=<hex> mepc=<hex>` and exits with code 4. Every other exception prints `trap: mcause=<hex> mepc=<hex> mtval=<hex>` and exits with code 63. Console bytes go to SimCtrl `PUTC` and the exit code to SimCtrl `EXIT` (`software/runtime/include/mmio.h` lines 74 to 77). The tick is `TX_TICK_CYCLES` = 10,000 (tunable default; change it only if a baseline build cannot finish a timing workload, record the reason in `results/report.md`, and use one value for every configuration and wait state). Build with `-march=rv32im_zicsr -mabi=ilp32` and the runtime's freestanding flags (`software/Makefile` lines 95 to 96).
4. `link.ld` places a section `.pools` at `0x8010_0000`, 16 KiB (fixed: this is the tagged region), and asserts the address. Every pool of every program lives there, sized with a macro `POOL_BYTES(blocks, block_size)` that each configuration defines.
5. Write `programs/pdvdemo.c` with three pools: 64 blocks of 12 bytes, 32 blocks of 28 bytes, and 1 block of 12 bytes. Three threads allocate, fill, verify and release from the first two. On the third pool, a holder releases only after `tx_thread_info_get` shows the other thread in `TX_BLOCK_MEMORY`, so the direct hand-off runs; count at least 100 hand-offs and print the count. Add one allocate that times out after 2 ticks and one ended by `tx_thread_wait_abort`. The output does not depend on interleaving and ends in `ok`.
6. Write the workloads of Stage 5 (`bp_walk`, `bp_api`, `bp_switch`, `bp_irq`, `bp_jitter`) and the fault cases of Stage 4, then commit `results/faults-expected.csv` with the fixed rows of Stage 4 and the student's predictions for `P0`, `P1` and `P2`. No fault case runs before this commit.
7. Run `threadx-test`, `threadx-faults` and `threadx-bench` (`bp_walk` only, `RAM_WAIT=0`) for `P0` and `P1`.

Pass conditions: `pdvdemo` prints the same output under `P0` and `P1`, and `make test-all` and `make -C 5-soc act4` still pass.

### Stage 1: software protection (`P2`, `P3`)
This stage fixes the allocator rules in software, where they are cheap to debug. `P3` then serves as the behavioral reference for `PA`.

1. Add `_tx_pool_find(header)`, which takes a physical address, to `threadx-tag.patch`. It walks `_tx_block_pool_created_ptr` and returns the pool whose range holds `header` on a stride boundary, without dereferencing `header`. Under `P2`, `P3`, `PA` and `PB`, `_txe_block_release` checks only for a null pointer, and `_tx_block_release` does, with interrupts disabled and in this order:
    1. under `PB`, split `block_ptr` into its alias and physical address, which every later step except the alias comparison uses, then find the pool from that address minus 4
    2. run the configuration's check (code or tag)
    3. require the header word to equal the pool's address

   Any failed step other than a `P2` code mismatch returns `TX_PTR_ERROR` and changes nothing.
2. `P2`: the stride becomes `block_size + 8`, laid out as `[code][link or owner][payload]`, so `block_ptr - 4` is still the link or owner word. `code` = ((word + &code + `K`) ^ `K`), where `word` is that link or owner value and `K` is a fixed dummy secret. The free list holds addresses of link words: the first is `pool_start + 4`, each link points to the next link word, and allocate returns the link word's address plus 4. Every write of the word rewrites the code. Allocate verifies the free head before following it, and release verifies before step 3. A mismatch prints `pdv: <hex>` and exits with code 5. Update the create-time capacity computation, including `_txe_block_pool_create`. Under `P2` each `pdvdemo` pool yields exactly its requested number of blocks, and one more `tx_block_allocate` with `TX_NO_WAIT` returns `TX_NO_MEMORY`; `pdvdemo` prints both checks.
3. `P3`, `PA`, `PB` share the layout: block headers unchanged, stride `block_size + 4` a multiple of 16 and every pool array `__attribute__((aligned(16)))` inside `.pools`, with `pool_size` equal to `POOL_BYTES`, so that no granule spans two blocks or two pools. `tx_block_pool_create` returns `TX_SIZE_ERROR` when the start, the stride or the range breaks this. Tag 0 means free. The tag functions are `tag_set(granule, t)` and `tag_get(granule)`, and the tags are:
    * create: every granule of the pool gets 0
    * allocate: every granule of the block gets 1
    * release to the free list: 0
    * release to a waiting thread: the granules get the new allocation tag, never 0, and the waiter receives the new pointer
    * delete: every granule of the pool gets 1, so that the memory can be reused
4. `P3`: `tag_set` and `tag_get` use a byte array of 1,024 entries. `software/threadx/pdv/asan.c`, built without instrumentation, defines the `__asan_{load,store}{1,2,4,8,N}_noabort` functions: an access inside `.pools` to a granule with tag 0 prints `tag: <hex>` and exits with code 4. Instrument application files only, never the kernel. Check with `objdump -d` that each injected access of the fault cases, and each payload access of `bp_walk`, is preceded by its call. Stack spills and reloads need none. With xPack GCC 15.2.0 the 8-byte and `N` callbacks appear for `long long` accesses and structure copies, and a call to `memcpy` or `memset` gets no check (`tail memcpy` with no callback before it), so the fault cases and workloads pass no pool memory to library functions, and `results/report.md` states this limit next to every `P3` claim.
5. Run `threadx-test`, `threadx-faults` and `threadx-bench` (`bp_walk` only, `RAM_WAIT=0`) for `P2` and `P3`.

Pass conditions: `pdvdemo` output equals that of `P1` apart from the two `P2` capacity lines, every `P3` row of the fault matrix matches, and no `P2` or `P3` run ends in `CRASH`.

### Stage 2: hardware specification
Commit `docs/tags.md` before any RTL. It fixes these rules.

* Parameter `tag` is 0, 1 or 2 (default 0), passed through `TASK_EMIT_PARAMS`, `SocConfig`, ChiselSim, the retire-log checker and the mutant builds. The emitter rejects other values.
* The table holds 1,024 entries of 4 bits (512 bytes) for the region `[0x8010_0000, 0x8010_4000)`. It is inside the core, resets to 0, and is read combinationally in MEM.
* One CSR, `mtagctl` at `0x7D0`, with bit 0 `EN` (reset 0) and all other bits reading 0.
* `tagset rs1, rs2` (`.insn r 0x0B, 0, 0, x0, rs1, rs2`) writes `rs2[3:0]` to the granule holding `rs1`. Outside the region it is an illegal instruction. `tagget rd, rs1` (funct3 1) returns that entry, or 0 outside the region. Under `tag=2` both decode the alias of `rs1` like a load and use the physical address; a `tagset` whose physical address is outside the region is an illegal instruction whatever the alias. Both work whether `EN` is set or not. Each takes one cycle in MEM, writes at commit, and `tagget` is a late result like a load for hazard purposes.
* Alias decode (`tag=2` only), independent of `EN`: an address in `[0x8000_0000, 0x8400_0000)` has alias `w` = bits 25 to 22, and its physical address has those bits cleared. The bus and the table see the physical address, and `mtval` holds the original one. Instruction fetch is not decoded.
* Tag fault, with `T` the entry of the granule: `EN` set, physical address in the region, and (`T` = 0, or `w` ≠ 0 and `T` ≠ `w`). An access with `w` ≠ 0 whose physical address is outside the region is an access fault regardless of `EN`.
* A tag fault is `mcause` 5 or 7. The instruction raises no bus request, leaves `req_sent` clear, completes without waiting for a response, and changes no register, memory or table entry. Misaligned still ranks first, so an access that reaches the check lies in one granule.
* No instruction takes more cycles than on the stock core under the same `RAM_WAIT`, and `tagset` and `tagget` take one. This is fixed. The area cost of the combinational read is measured in Stage 5, and its timing in Stage 6 item 2 (stretch).

### Stage 3: hardware (`TAG=1`, then `TAG=2`)
1. Add the table, CSR, instructions and check to the T4 pipeline used by T5. `TagSpec` (in `4-pipeline`, all three variants) tests each rule of `docs/tags.md`, and asserts that `dmem.req.valid` stays low for a faulting instruction. It includes `tagset` followed at once by a load and a store to that granule, `tagget` followed by a use, and an interrupt pending on each of them.
2. Extend `Iss.scala` behind a `tag` option, written from `docs/tags.md` and not from the RTL. Extend the T4 and T5 random generators, only when `tag` ≥ 1, with a prologue that fills the table and a final loop that reads all entries with `tagget`, so that the existing retire records compare the table. The generators stop at the first exception (`RandomProgramX.scala`), so under `tag` ≥ 1 the prologue installs a handler that, for `mcause` 5 or 7 only, advances `mepc` by 4 and returns. The prologue also places the generator's data area (the region that `s10` and `s11` address, from the bootcamp's `riscv.RandomProgram`) inside `[0x8010_0000, 0x8010_4000)`, and `docs/tags.md` states its base and size; under `tag=2` the generator gives a quarter (tunable, if the alias decode needs more cover) of the random accesses a nonzero alias. A run passes only after all 1,024 readbacks, and over the 500 programs per variant the log reports at least 1,000 faulting and 1,000 passing tagged accesses (tunable, upward only).
3. Update the 171-address expectations of `CsrSpec` for `tag` ≥ 1 only (172), and list every changed expectation in `docs/tags.md`.
4. Add the alias decode. Extend the specs with addresses `0x803F_FFFC`, `0x8040_0000`, `0x83FF_FFFC` and `0x8400_0000`, matching and mismatching tags, and a fetch from an alias.
5. Add `scripts/check-stock.sh`: with `tag=0`, the emitted SystemVerilog of each of `Stall`, `Forward` and `EarlyBranch` equals that of the completed T1 to T5 commit recorded in `results/toolchain.txt`, after `// @[` source locators are removed. The lab skeleton at `f6c3eca` does not compile, so it is not the reference.
6. Add the mutants `tag-no-check`, `tag-loads-only`, `tag-late-fault` (the request is sent before the fault), `win-no-strip` and `win-no-compare`. `sim/task.mk` lines 93 to 95 reject any `MUTANT` outside `MUTANTS`, so `4-pipeline/Makefile` and `5-soc/Makefile` add the five names to `MUTANTS` only when `TAG` is 1 or 2 (`win-*` only when it is 2), and the `TAG=0` list stays as it is. `scripts/gates.sh` runs `make -C 4-pipeline test TAG=<t> MUTANT=<name>` for each and requires a successful elaboration and then a failed assertion, logged to `results/gates/<name>.log`; a rejection by `task.mk` counts as a failed gate.

Pass conditions: `check-stock.sh` and all five mutant gates pass, and on both `TAG` values `make test-all`, `make -C 5-soc act4 test-programs cosim-programs` and `make -C 5-soc cosim-random` (500 programs per variant) report no failure.

### Stage 4: hardware pool builds and fault injection (`PA`, `PB`)
1. `PA` and `PB` reuse the Stage 1 pool code with `tag_set` and `tag_get` as the two instructions. Set `EN` in `start.S`. The kernel reads and writes headers of free blocks, so wrap those accesses (create, allocate, release) in a guard that does `csrrci old, 0x7D0, 1` and later writes `old` back. A guard is used only with interrupts disabled and is closed before every `TX_RESTORE` and every suspension. The create loop disables interrupts once per block, since stock code runs it with them enabled.
2. `PB`: allocation tags cycle 1 to 15 through a per-pool field (first allocation 1), `tx_block_allocate` returns the pointer in the alias equal to the tag, and release also requires alias ≠ 0 and equal to the tag. The kernel's free list holds physical addresses.
3. Run `threadx-test` and `threadx-faults`.

Each fault case is one program in `software/threadx/faults/`, built per configuration, run by `scripts/fault-run.sh`, and recorded in `results/faults.csv`. Injected accesses are `volatile` C accesses through integer-derived pointers, checked in the disassembly. Every stored value is `0x5A5A5A5A`, or the byte `0x5A`. Before the injection a case prints `expect <hex>`, the address it is about to use, and the script compares it with the `tag:` line. In hardware builds the line's `mcause` must also be 5 for a load and 7 for a store.

Outcomes are `TAG` (exit 4, with the expected address and access type), `PDV` (exit 5), `API` (a ThreadX call returns an error), `MISSED` (the case runs to the end with no report), `INVALID` (a precondition fails, exit 6) and `CRASH` (anything else).

The pool for every case has 4 blocks of 12 bytes unless stated, and `p0`, `p1` are its first two blocks. `stride` is the configuration's own.

| Case | Injection | `P3` | `PA` | `PB` |
|---|---|---|---|---|
| C1 | `p1` free: store a word at `p0 + 12`, then allocate | TAG | TAG | TAG |
| C2 | `p1` allocated: store `0x5A5A5A5A` at `p0 + 12`, then release `p1` | API | API | TAG |
| C3 | `p1` allocated: store a byte at `p0 + stride` | MISSED | MISSED | TAG |
| C4 | pool of 10-byte blocks (rounded to 12): store byte 10 | MISSED | MISSED | MISSED |
| C5 | store `0x5A5A5A5A` at `p0 - 4`, then release `p0` | API | API | API |
| C6 | release `p0`, then load from `p0` | TAG | TAG | TAG |
| C7 | release `p0`, then store to `p0` | TAG | TAG | TAG |
| C8 | release `p0`, store at `p0 - 4`, then allocate | TAG | TAG | TAG |
| C9 | release `p0` twice | API | API | API |
| C10 | 1-block pool: allocate `p`, release, allocate `q`, release `p` | MISSED | MISSED | API |
| C11 | release `p0 + 4` | API | API | API |
| C12 | release the address of a stack array | API | API | API |
| C13(`k`) | 1-block pool: allocate `p`, release, do `k - 1` allocate and release pairs, allocate and hold, store to `p` | MISSED | MISSED | TAG unless 15 divides `k` |

C13 runs for every `k` from 1 to 31 (fixed). Every cell above is a pass condition. `P0`, `P1` and `P2` cells are the student's committed predictions: a difference is explained from the disassembly and the retire log, and does not fail the project.

Pass conditions: all `P3`, `PA` and `PB` cells match, the `P3` and `PA` columns are identical, `pdvdemo` output equals that of `P1` with at least 100 hand-offs, and `threadx-tag.patch` applies to a clean copy.

### Stage 5: measurements and cost
All runs use `Forward`, `TICK_DIVISOR=1`, `RAM_WAIT` 0 and 2. `RAM_WAIT=2` belongs to report question T5.Q2, so `predicted` refuses those runs until `notes/t5-q2.md` is committed and pushed (`scripts/student-id.py` lines 33 to 43); commit it before the first `RAM_WAIT=2` run. The simulation is deterministic: three runs of every configuration must give identical samples. The `bp_walk`, `bp_api` and `bp_switch` workloads mark windows with an inline store to SimCtrl `MARK` (not `bench_mark_start()`, which also programs counters), and `scripts/analyze.py` turns the retire logs into `results/measurements.csv` (`workload,config,ram_wait,sample,cycles,instret`), after subtracting an empty window. `bp_irq` and `bp_jitter` keep their samples in an array, print them after the run, and `analyze.py` adds them to the same file with `instret` empty. The `workload` column names the two `bp_api` operations apart, as `bp_api_allocate` and `bp_api_release`.

| Workload | What one sample is | What it shows |
|---|---|---|
| `bp_walk` | one traversal of 64 linked 28-byte nodes (a next pointer and six 32-bit words), interrupts off, 1,000 samples; each visit reads the next pointer and reads and rewrites the six words through `volatile` pointers, and the visit count of 64 and a checksum computed separately on the host from the same seed are verified | the cost per checked access, the main result |
| `bp_api` | one allocate, and separately one release, interrupts off, 1,000 samples each | allocator cost |
| `bp_switch` | one round of two equal-priority threads that each allocate, fill, release and `tx_thread_relinquish`, 10,000 rounds | cost with scheduling |
| `bp_irq` | `mtime`, read first in the C trap handler, minus the deadline programmed in `mtimecmp`. The handler sets the next deadline to the current `mtime` plus the next offset from a recorded seed, for 1,000 interrupts, while allocations run. The kernel tick is off, so the workload owns `mtimecmp`. The seed, the generator and the offset range are in `software/threadx/programs/timing.h`, fixed at its first commit and equal in every configuration | interrupt response |
| `bp_jitter` | `mtime` at the end of the job minus the `mtimecmp` deadline of the tick that released it (`timer.c` records it), for a high-priority thread released every 2 ticks, 1,000 releases, while a low-priority thread uses the pool. A sample above `2 * TX_TICK_CYCLES` cycles is also counted as a missed deadline, and a release with no sample counts as missed | jitter (maximum minus minimum) |

1. Report median, 99th percentile (rank `ceil(0.99 N)`) and maximum per workload, configuration and wait state, and plot them with gnuplot to `results/pdv-cycles.png`.
2. Attribute each `bp_api` difference from `P1` to functions and to instructions and stall cycles, using the retire logs and `riscv-none-elf-nm -n` of each ELF. `scripts/analyze.py` writes `results/bp_api-attribution.csv` (`config,ram_wait,operation,function,instructions,stall_cycles`), and its sum per configuration, wait state and operation equals the window cycles exactly.
3. Report metadata and space: the 512-byte table, the `P3` array, the `P2` word per block, padding forced by the 16-byte stride for requested sizes 4 to 64, and code size from `size`.
4. Report logic area: synthesize the core module without RAM and devices for `TAG` 0, 1 and 2 with one pinned Yosys version (YoWASP is acceptable) and `synth_ecp5`, and give LUT, flip-flop and RAM counts and the script. `scripts/synth-tags.sh <t>` emits the `Forward` core for `TAG=<t>`, runs `synth_ecp5 -top CPU`, `stat` and `ltp -noff`, keeps the log in `results/synth/` and appends a row to `results/area.csv`.

Pass conditions: the retire log of each `bp_walk` window shows exactly 64 next-pointer loads, 384 payload loads and 384 payload stores inside `.pools`, the `bp_walk` samples of `PA` and `PB` equal those of `P1` cycle for cycle at both wait states, `P3` is reported relative to them, and `results/report.md` states for every configuration which cases it misses next to what it costs.

### Stage 6 (stretch)
In this order, after every mandatory gate passes.

1. Randomized `PB` tags that avoid the neighbor's and the previous tag, compared with the cyclic policy over C3 and C13.
2. Place and route the three cores with a pinned nextpnr for one device (tunable default ECP5 `LFE5U-25F`), five seeds, and report median and range of Fmax and the critical path.
3. `pdvtag rd, rs1, rs2`, returning ((`rs1` + `rs2` + `K`) ^ `K`) with `K` in a write-once unreadable CSR, used to verify the thread entry function and timer callbacks before the call, with corruption cases added to the matrix first.
4. A stack bound CSR, switched with the thread, that faults a store with base register `sp` below the bound. State that stores through other registers are not covered, and compare with `TX_ENABLE_STACK_CHECKING`.

Return-address verification and the byte pool are out of scope.

## Expected Deliverables
* `software/threadx/` (board support, `pdvdemo`, five workloads, fault cases, `pdv/asan.c`, `threadx-tag.patch`) and the `threadx-test`, `threadx-faults` and `threadx-bench` targets
* `docs/tags.md`, committed before the RTL
* the `TAG=1` and `TAG=2` RTL, the golden-model extension, `TagSpec`, `scripts/check-stock.sh` and `scripts/gates.sh` with its logs in `results/gates/`
* `results/toolchain.txt`, `results/faults-expected.csv` (committed before any fault run) and `results/faults.csv`
* `results/measurements.csv`, `results/bp_api-attribution.csv`, `results/pdv-cycles.png`, `scripts/synth-tags.sh` with `results/area.csv`, and `results/report.md`

:::info
Do not change the requirements above without the instructor's approval.
Append your development log in the next section.
:::

## Stage 0, item 1: T1 to T5 complete, toolchain recorded (2026-12-29)

Base: my fork was rebased onto the latest `upstream/main`, so its history contains `f6c3eca`, the revision this project starts from. The completed T1 to T5 commit is `02fde37`. `HEAD` is `2d0e850`, which only adds `notes/term_project.md` on top of it, so the RTL is the same.

`make check-blanks` prints one line per task:

```
Task 1: 0 blanks, EXERCISES.md lists 14: MISMATCH
Task 2: 0 blanks, EXERCISES.md lists 14: MISMATCH
Task 3: 0 blanks, EXERCISES.md lists 12: MISMATCH
Task 4: 0 blanks, EXERCISES.md lists 10: MISMATCH
Task 5: 0 blanks, EXERCISES.md lists 11: MISMATCH
```

The target exits with status 2 because it compares the blank count with the number of exercises that `EXERCISES.md` lists, and I have filled every blank. As the specification says, the printed counts are the gate. All five tasks show 0 blanks, none of the 40 per-exercise lines reports a remaining blank, and no orphan blank is reported.

The starting-point checks also pass on this tree:

* `make -C 5-soc test`: 116 tests succeeded, 0 failed (run before the rebase; to be run again before Stage 0 is closed).
* `make -C 5-soc test-programs`: exit status 0.
* `make -C 5-soc cosim-programs`: exit status 0, 17 programs agree with the golden model.

`results/toolchain.txt` records `git rev-parse HEAD`, `verilator --version` (Verilator 5.054) and `riscv-none-elf-gcc --version` (xPack GCC 15.2.0). `riscv-none-elf-gcc` is not on `PATH` here; it lives in `~/riscv/toolchain/bin`, which the software Makefile finds through `$(RISCV)`. Yosys and gnuplot are not installed yet; Stage 5 needs them.

## Stage 0, item 2: `make fetch-threadx` and the copy of the sources (2026-12-29)

The top-level `Makefile` gains five variables and two targets, written like the existing `fetch-rv32emu`:

* `THREADX_URL`, `THREADX_COMMIT` (`b2868c3d2849aab95d04cedcf8885d3f81798c86`), `THREADX_DIR` (`externals/threadx`), `THREADX_SRC` (`build/threadx/src`) and `THREADX_PATCH` (`software/threadx/threadx-tag.patch`).
* `fetch-threadx` runs `scripts/fetch-repo.sh` on that pin. The clone is a read-only dependency under `externals/`, which `.gitignore` already covers.
* `threadx-src` depends on `fetch-threadx`. It removes `build/threadx/src` with `safe-rm.py`, copies `common/` and `ports/risc-v32/{common,gnu/inc,gnu/src}` there with the relative paths kept, and applies `threadx-tag.patch` only if the file exists. The patch is written in Stage 1, so nothing is patched yet.

I did not add `fetch-threadx` to the `fetch` target, so `make fetch` behaves as before, and I did not touch `distclean`, which therefore leaves `externals/threadx` in place.

Results:

* `make fetch-threadx` exits with 0 and `git -C externals/threadx rev-parse HEAD` prints `b2868c3d2849aab95d04cedcf8885d3f81798c86`. The clone is clean and takes 119 MB, because it holds all ports, samples and tests.
* `make threadx-src` copies 208 files (2.4 MB). `common/src` holds the block pool files (`tx_block_allocate.c`, `tx_block_release.c`, `tx_block_pool_create.c`, `txe_block_release.c` and the others).
* `tx_port.h` line 91 includes `../../common/tx_port_riscv32_common.h`, as the specification says, and that header is in the copied `ports/risc-v32/common`.
* The copied set is enough to compile the kernel: all 185 C files of `common/src` compile with `riscv-none-elf-gcc -c -march=rv32im_zicsr -mabi=ilp32 -ffreestanding -Ibuild/threadx/src/common/inc -Ibuild/threadx/src/ports/risc-v32/gnu/inc`. This is a compile check only. Nothing is linked or run yet.
* The board example that item 3 starts from is `externals/threadx/ports/risc-v32/gnu/example_build/qemu_virt/`. It is not copied, because the board code is my own under `software/threadx/mycpu/`.

## Stage 0, item 3, step 1: a first program boots on MyCPU (2026-12-30)

I read the board example `externals/threadx/ports/risc-v32/gnu/example_build/qemu_virt/` and compared it with the C runtime of the course. Its CLINT addresses (`mtime` at `+0xBFF8`, `mtimecmp` at `+0x4000`) and the split 32-bit `mtimecmp` write are the same as on MyCPU, so `timer.c` will need almost no change. Its NS16550 UART driver and its PLIC driver do not fit: MyCPU has a different UART register file and no PLIC, so console output and exit go through SimCtrl (`PUTC` at `0x1000_1004`, `EXIT` at `0x1000_1000`).

New files under `software/threadx/mycpu/`:

* `start.S` is the start code (from `entry.S`): it ends the run by writing the return value of `main` to SimCtrl `EXIT`, which the example does not do.
* `link.ld` (from `link.lds`) adds the section `.pools` at `0x8010_0000` (NOLOAD) with two `ASSERT`s: the program must end below it and the pools must fit in 16 KiB. `_end` is `0x8010_4000`, so ThreadX will take its first free memory above the pools. The stack is the top 64 KiB of the 4 MiB RAM.
* `boot_test.c` prints `boot ok` through `PUTC` and returns 0. It only checks the two files above and will be replaced.

Results:

* It builds with `riscv-none-elf-gcc -march=rv32im_zicsr -mabi=ilp32 -O2 -ffreestanding -nostdlib -static -T link.ld`. The section headers show `.text` at `0x80000000` and `.pools` at `0x80100000`.
* On the T5 simulator (`build/t5-forward/Vsim +elf=... +max-cycles=100000`) it prints `boot ok`, reports `cycles=131 instret=62` and exits with code 0. Nothing from ThreadX is linked yet.

How the program runs and where the output goes:

```
1. Build: start.S + boot_test.c + link.ld  ->  boot.elf
   (.text at 0x8000_0000, _start is the first function)

2. Vsim starts with +elf=boot.elf
   The harness writes the code into the simulated RAM (from 0x8000_0000).
   The core resets with pc = 0x8000_0000.

3. The core executes 62 instructions:
   _start:  set gp, set sp = 0x8040_0000, clear .bss (empty here)
            -> call main
   main:    loop over 'b','o','o','t',' ','o','k','\n'
            -> store each byte to 0x1000_1004 (SimCtrl PUTC)
            -> return 0
   _start:  store a0 (= 0) to 0x1000_1000 (SimCtrl EXIT)
            -> spin

4. The harness sees the write to EXIT and stops; its exit code is 0.
```

The core prints nothing itself. Each store to `PUTC` crosses the T5 bus to SimCtrl, which raises `io_putc_valid`; `sim/main.cpp` (the Verilator harness on the host) prints the byte to stdout. There are two separate channels: the text on stdout (for people and for the checks that compare output) and the exit code (for the scripts that tell `ok`, tag fault 4 and other traps 63 apart). The line `cycles=131 instret=62` is the harness's own statistics, not program output.

## Stage 0, item 3, step 2: one ThreadX thread runs on MyCPU (2026-12-30)

New files under `software/threadx/mycpu/`, and what differs from the `qemu_virt` example:

* `timer.c` and `timer.h` come from `hwtimer.c`. The CLINT addresses and the split `mtimecmp` write are the same. The tick is `TX_TICK_CYCLES` = 10,000 `mtime` counts (`mtime` counts cycles because `TICK_DIVISOR` is 1), and the handler advances from the previous deadline, so trap latency does not add up.
* `tx_initialize_low_level.S` keeps the trap entry and `_tx_initialize_low_level`, but enables only `MTIE` and calls only `hwtimer_init`: there is no PLIC and no NS16550 UART. `_end` is `0x8010_4000`, so the first free memory of the kernel is above the pools.
* `trap.c` is new. A load or store fault (`mcause` 5 or 7) whose `mtval` is in `[0x8010_0000, 0x8010_4000)` after clearing alias bits 25 to 22 prints `tag: <mtval> mcause=<hex> mepc=<hex>` and exits with 4. Every other exception prints `trap: mcause=<hex> mepc=<hex> mtval=<hex>` and exits with 63. Bytes go to SimCtrl `PUTC`, the code to SimCtrl `EXIT`.
* `board.c` has `memset` and `memcpy`, the only library functions the kernel needs. `thread_test.c` creates one thread that prints, sleeps for two ticks, prints again and exits with 0.
* I did not copy `csr.h`: the port only uses `mstatus`, `mepc`, `mret` and `wfi`, so the three constants needed are defined in the assembly file.

Results (built by a throwaway script: all of `common/src`, the port's `src` except its own `tx_initialize_low_level.S`, and the files above, with `-march=rv32im_zicsr -mabi=ilp32 -O2 -ffreestanding -nostdlib`; the Makefile targets come with item 7):

* `thread_test.c` links to 32.8 KiB of code and runs on the T5 simulator: it prints `thread start`, then `thread ok`, and exits with 0 after 56,782 cycles.
* A store to the unmapped address `0x3000_0000` inside `tx_application_define` prints `trap: mcause=0x00000007 mepc=0x80007e50 mtval=0x30000000` and exits with 63.
* The `tag:` path with exit code 4 is not tested: nothing in the stock core can fault inside the pool region. It is first exercised with the tag hardware in Stage 3.

How ThreadX is wired in and how the thread runs:

```
1. Inputs (the kernel is not modified; there is no patch yet):
   build/threadx/src/common/src/*.c           kernel, copied by `make threadx-src`
   build/threadx/src/ports/risc-v32/gnu/src   port: context save/restore, scheduler,
                                              thread stack build (not its own
                                              tx_initialize_low_level.S)
   software/threadx/mycpu/                    start.S, link.ld, timer.c,
                                              tx_initialize_low_level.S, trap.c,
                                              board.c, thread_test.c
   All of it is compiled with -march=rv32im_zicsr -mabi=ilp32 and linked by link.ld
   into one ELF. The kernel needs memset/memcpy only; board.c provides them.

2. Boot (the same as step 1, then the kernel):
   _start -> main -> tx_kernel_enter()
   tx_kernel_enter calls, in this order:
     _tx_initialize_low_level   (our file): save sp, set the first free memory to
                                _end (0x8010_4000), enable only MTIE, arm the first
                                tick with hwtimer_init, set mtvec = trap_entry
     the kernel's own table setup
     tx_application_define      (thread_test.c): tx_thread_create(entry, 2 KiB stack)
     _tx_thread_schedule        picks the thread, builds its frame and does mret

3. The thread runs entry():
   prints "thread start" (SimCtrl PUTC), calls tx_thread_sleep(2)
   -> the kernel suspends the thread; the scheduler has nothing else to run and idles

4. Every 10,000 cycles mtime reaches mtimecmp:
   MTIP -> trap_entry (our file) -> _tx_thread_context_save (port)
        -> trap_handler (trap.c): mcause 0x80000007
             hwtimer_handler        move mtimecmp to the next deadline
             _tx_timer_interrupt    the kernel counts the tick
        -> _tx_thread_context_restore (port) -> mret

5. After the second tick the sleep has expired, the kernel makes the thread ready,
   the scheduler switches to it, and entry() continues:
   prints "thread ok", stores 0 to SimCtrl EXIT; the harness stops with exit code 0.
```

The start code, the link script, `trap_entry`, `trap_handler`, the timer driver and `board.c` are ours. Thread creation, scheduling, the sleep list and the context switch are the kernel's and the port's own code (the ELF has `_tx_thread_create`, `_tx_thread_sleep`, `_tx_thread_schedule`, `_tx_thread_context_save` and `_tx_timer_interrupt`). The sleep can only end if the timer interrupt, the trap entry and the context switch all work.

## Stage 0, item 4: pools live in the tagged region (2026-12-31)

`link.ld` already places `.pools` at `0x8010_0000` (16 KiB, NOLOAD) with two `ASSERT`s since item 3. This item adds the macros that every program uses to put a pool there, in `software/threadx/mycpu/pool.h`:

* `POOL_STRIDE(block_size)` is `block_size + POOL_HEADER`, with `POOL_HEADER` 4 by default (the link or owner word in front of each block). A configuration that adds a code word defines it as 8, which is how each configuration gets its own `POOL_BYTES`.
* `POOL_BYTES(blocks, block_size)` is `blocks * POOL_STRIDE(block_size)`, the value to pass as `pool_size`.
* `POOL_ARRAY(name, blocks, block_size)` declares the array in section `.pools`, aligned to 16 bytes (one granule).

`pool_test.c` checks the macros with the real kernel: a pool of 64 blocks of 12 bytes is created, one block is allocated and released.

Results:

* `POOL_BYTES(64, 12)` is 1,024 bytes. The ELF has `.pools` of 1,024 bytes and `pool_mem` at `0x80100000`, so the pool starts at the first granule of the region. `_end` stays at `0x80104000`.
* On the T5 simulator `pool_test.c` prints `pool ok` and exits with 0 after 15,923 cycles. It checks that the array is inside `[0x8010_0000, 0x8010_4000)` and 16-byte aligned, that the stride 16 is a multiple of 16, that the pool has 64 blocks, that the first block pointer is the array address plus 4, and that a release brings the available count back to 64.
* A pool of 2,000 blocks (32,000 bytes) is rejected at link time with `the pools exceed 16 KiB`, so a pool that does not fit cannot be built.
* The multiple-of-16 rule is checked only for the 64x12 pool of `pool_test.c`; the check that `tx_block_pool_create` returns `TX_SIZE_ERROR` for a bad start, stride or range belongs to the kernel patch of Stage 1.

## Stage 0, build rule for items 3 and 4 (2026-12-31)

The check programs of items 3 and 4 were first built with a throwaway script outside the repository. The rule that replaces it is the one the spec names as the only entry point: `make -C 5-soc threadx-test CONFIG=<c>`. It is at the end of `5-soc/Makefile`.

Two things are built separately:

* `Vsim`, the model of the SoC. The Chisel design becomes `SimTop.sv`, Verilator turns it into C++ and `g++` builds it together with `sim/main.cpp` into `build/t5-forward/Vsim`, a program for the host. SimCtrl is a device inside this model. `Vsim` is built once and only rebuilt when the hardware changes.
* One ELF per check program, built with `riscv-none-elf-gcc` (from `RISCV`, default `$HOME/riscv/toolchain`). There is no operating system to load a kernel, so the kernel, the port, the board support and the program are linked into that one ELF, and `Vsim +elf=<file>` runs it.

What goes into each ELF (every source file becomes one `.o` in `build/threadx/<c>/`):

* kernel: `build/threadx/src/common/src/*.c`, 185 files, ThreadX itself. The copy comes from `make threadx-src`, made once.
* port: `build/threadx/src/ports/risc-v32/gnu/src/*.S`, the assembly that switches threads and enters and leaves interrupts. The port's own `tx_initialize_low_level.S` is left out: it is written for the QEMU board (PLIC, UART), and `software/threadx/mycpu/` has one for MyCPU. Linking both would define the same symbols twice.
* board support and programs: `start.S`, `timer.c`, `trap.c`, `board.c`, `tx_initialize_low_level.S` and the program (`boot_test.c`, `thread_test.c`, `pool_test.c`) from `software/threadx/mycpu/`. `boot_test` needs no kernel and links only `start.S` and itself.

`link.ld` decides where each part goes (`_start` at `0x8000_0000`, `.pools` at `0x8010_0000`).

* `CONFIG=p0` adds `-DTX_DISABLE_ERROR_CHECKING` and `CONFIG=p1` adds `-DTX_ENABLE_STACK_CHECKING`; any other value stops with an error.
* A program passes when the model exits with 0 and prints its line (`boot ok`, `thread ok`, `pool ok`). A second run rebuilds nothing.
* Results: `p0` boot_test 131, thread_test 56,540, pool_test 15,703 cycles; `p1` 131, 57,410, 15,973 cycles; all six pass (the trap handler reads `mtime` first since the workloads of item 6, which moved these counts by a few cycles). The earlier numbers (56,782 and 15,923) came from a build without `-DTX_DISABLE_ERROR_CHECKING`, so they are not comparable with `p0`.
* `make -C 5-soc test-programs` still passes (24 programs). `threadx-faults`, `threadx-bench` and `pdvdemo` as the test are still to do.

## Stage 0, item 5: pdvdemo (2027-01-01)

`software/threadx/programs/pdvdemo.c` is built and run with the other check programs by `make -C 5-soc threadx-test CONFIG=<c>`. It passes when the model exits with 0 and prints the line `ok`. Only thread 0 prints, and the threads run at priority 2 without time slicing, so a switch happens only when a thread blocks or calls `tx_thread_relinquish`; the output does not depend on how they interleave.

The three pools, all made with `POOL_ARRAY` in `.pools` (which ends at `0x80100810`):

| Pool | Blocks | Block size | Stride | Address | Used by |
|---|---|---|---|---|---|
| `a` | 64 | 12 bytes | 16 | `0x80100000` | plain traffic |
| `b` | 32 | 28 bytes | 32 | `0x80100400` | plain traffic |
| `c` | 1 | 12 bytes | 16 | `0x80100800` | hand-off, timeout, abort |

The four phases, stepped by thread 0 through a shared `phase` variable:

| Phase | Threads | What is done | What is checked |
|---|---|---|---|
| 1. Plain traffic | 0, 1, 2 | 20 rounds on pool a (8 blocks at a time) and pool b (4 at a time): allocate, fill with a pattern of thread, round, block and byte, yield, verify, release | each block lies in its pool at the stride; every pattern is intact; all blocks are free afterwards |
| 2. Hand-off | 1, 2 | pass the only block of pool c back and forth; the holder releases only when `tx_thread_info_get` shows the other thread in `TX_BLOCK_MEMORY` | after each release the pool still has 0 free blocks, so the block went to the waiter and not to the free list; 100 hand-offs are counted |
| 3. Timeout | 0 | holds the block of pool c and allocates again with a wait of 2 ticks | the call returns `TX_NO_MEMORY` after at least 2 ticks |
| 4. Abort | 0, 1 | thread 1 allocates from pool c without a time limit; thread 0 waits until it is in `TX_BLOCK_MEMORY` and calls `tx_thread_wait_abort` | the call of thread 1 returns `TX_WAIT_ABORTED` |

After phase 2 both threads wind down: one more block goes to the waiter (not counted) and the last release puts it on the free list. At the end all three pools must have all their blocks free.

Output, the same in every configuration:

```
pools ok
handoffs 100
timeout ok
abort ok
ok
```

Results on the T5 model (`build/t5-forward/Vsim`):

| Configuration | Flag | Exit | Cycles | Instructions | Output |
|---|---|---|---|---|---|
| `p0` | `TX_DISABLE_ERROR_CHECKING` | 0 | 718,739 | 340,993 | as above |
| `p1` | `TX_ENABLE_STACK_CHECKING` | 0 | 822,899 | 385,968 | identical to `p0` |

The outputs are compared without the `cycles=` line that the model prints itself:

```
diff <(grep -v '^cycles=' build/threadx/p0/pdvdemo.out) <(grep -v '^cycles=' build/threadx/p1/pdvdemo.out)
```

Not done yet for this item: `make test-all` and `make -C 5-soc act4`, which the spec requires to still pass.

## Stage 0, item 6, part 1: the fault cases (2027-01-01)

The thirteen cases are the programs `c01.c` to `c13.c` in `software/threadx/faults/`, with `fault.h` for what they share. Each does the injection of the table of Stage 4 in `tx_application_define`, on a pool of 4 blocks of 12 bytes (1 block for C10 and C13). The injected access is a `volatile` load or store at an address computed as an integer, with the value `0x5A5A5A5A` (the byte `0x5A` for C3 and C4), and `expect 0x<address>` is printed just before it, in the format of the `tag:` line of the trap handler. C13 takes `k` from `-DK=<k>`.

The cases:

| Case | Injected access | Address printed by `expect` |
|---|---|---|
| C1 | word store, then allocate | `p0 + 12` |
| C2 | word store, then release `p1` | `p0 + 12` |
| C3 | byte store | `p0 + stride` |
| C4 | byte store in a pool of 10-byte blocks (the kernel rounds them to 12, checked) | `p0 + 10` |
| C5 | word store, then release `p0` | `p0 - 4` |
| C6 | release `p0`, then word load | `p0` |
| C7 | release `p0`, then word store | `p0` |
| C8 | release `p0`, word store, then allocate | `p0 - 4` |
| C9 | second release of `p0` | `p0` |
| C10 | in a pool of one block: allocate `p`, release, allocate `q`, release `p` | `p` |
| C11 | release of `p0 + 4` | `p0 + 4` |
| C12 | release of the address of a stack array | the address of the array |
| C13(`k`) | in a pool of one block, `k` rounds, then word store to the old `p` | `p` |

How a case ends, which `fault-run.sh` will turn into the outcome:

| Last output | Exit code | Outcome |
|---|---|---|
| `tag: ...` from the trap handler | 4 | `TAG` |
| `pdv: ...` from `P2` | 5 | `PDV` |
| `api: 0x<status>`, a ThreadX call refused | 0 | `API` |
| `done`, the case ran to the end | 0 | `MISSED` |
| `invalid: <why>`, a precondition fails | 6 | `INVALID` |
| anything else | other | `CRASH` |

The cases are built, not run: no case may run before the predictions are committed. All of them build without a warning for `p0` and `p1`, and the disassembly of `p0` shows each injected access with the expected base and offset.

## Stage 0, item 6, part 2: the predictions (2027-01-01)

`results/faults-expected.csv` has a row for each case (C13 for each `k`, 43 rows) with the columns `case,P0,P1,P2,P3,PA,PB,reason`. `P3`, `PA` and `PB` are copied from the table of Stage 4 and checked against it by a script. `P0`, `P1` and `P2` are my predictions from the ThreadX source and the design of `P2`, made before any case ran:

| Case | `P0` | `P1` | `P2` | Why |
|---|---|---|---|---|
| C1 | `MISSED` | `MISSED` | `PDV` | allocate takes the block and never follows the damaged link; `P2` checks the code of the free head |
| C2 | `CRASH` | `CRASH` | `PDV` | release reads through the damaged owner word `0x5A5A5A5A`; `P2` checks the code |
| C3 | `MISSED` | `MISSED` | `MISSED` | a store into the next allocated block is a legal access |
| C4 | `MISSED` | `MISSED` | `MISSED` | the byte is inside the block rounded to 12 bytes |
| C5 | `CRASH` | `CRASH` | `PDV` | as C2, with the owner word of `p0` |
| C6 | `MISSED` | `MISSED` | `MISSED` | a load from a free block is legal without tags |
| C7 | `MISSED` | `MISSED` | `MISSED` | a store into the payload of a free block is legal without tags |
| C8 | `MISSED` | `MISSED` | `PDV` | as C1: the damaged link is not followed; `P2` checks it |
| C9 | `MISSED` | `API` | `API` | `P0` (unsure) takes the link word as a pool; `P1` finds a wrong pool id; `P2` finds that the owner word is not the pool |
| C10 | `MISSED` | `MISSED` | `MISSED` | `p` and `q` are the same block, so the release looks valid |
| C11 | `CRASH` | `API` | `API` | `P0` (unsure) reads payload word 0 as a pool; `P1` refuses the null pool; `P2` finds no block start |
| C12 | `CRASH` | `API` | `API` | `P0` (unsure) reads the word before the array as a pool; `P1` finds a wrong pool id; `P2` finds no pool |
| C13(`k`), every `k` | `MISSED` | `MISSED` | `MISSED` | a store into the payload is legal; the code words are not touched |

All `CRASH` cells assume that the core turns a bus error into an access fault.

## Stage 0, item 6, part 3: the workloads (2027-01-01)

The five workloads are programs in `software/threadx/programs/`, built like the other check programs (`bp_walk`, `bp_api`, `bp_switch`, `bp_irq`, `bp_jitter`). `timing.h` holds what they share: the SimCtrl markers, the output helpers, the seed `0x1F2E3D4C` with an xorshift32 generator, the number of samples and the range of `bp_irq`. They are not in `TX_PROGRAMS`, because they measure and do not test; `threadx-bench` of item 7 will run them.

| Workload | One sample | How it is taken |
|---|---|---|
| `bp_walk` | one traversal of 64 linked 28-byte nodes, 1,000 times | a window between the markers, interrupts off; a visit reads the next pointer and reads and rewrites six words; the visit count of 64 and the checksum `0xf46085a6` of the 384 seeded words (computed on the host with the same seed) are checked after each window |
| `bp_api` | one allocate, and one release | two windows for each of the 1,000 rounds, allocate first, interrupts off |
| `bp_switch` | one round of two equal-priority threads, each allocates, fills, releases and relinquishes | one window of thread 0 for each of the 10,000 rounds, which holds the work of thread 1 |
| `bp_irq` | `mtime` read first in the trap handler minus the deadline in `mtimecmp` | 1,000 interrupts while a thread allocates and releases; the deadline of the next one is `mtime` plus 2,000 plus a random number below 1,024; the samples are printed after the run |
| `bp_jitter` | `mtime` at the end of a job minus the deadline of the tick that released the thread | a thread of priority 1 is released every 2 ticks, 1,000 times, while a thread of priority 3 uses the pool; a sample above 20,000 cycles or a release with no sample counts as missed |

Two changes in the board support, for `bp_irq` and `bp_jitter`: `timer.c` records the deadline of the tick it serves in `hwtimer_deadline`, and the trap handler of `trap.c` reads `mtime` as its first statement and calls `hwtimer_hook` with it when a workload has set one, in place of the tick. `bp_irq` sets the hook and moves `mtimecmp` to the maximum first, so that the first tick of the kernel, which is armed at start-up, does not fire as a sample (it did, as a first sample of 62,493 cycles).

Results on the T5 model, all runs complete and print `ok`:

| Workload | `p0` | `p1` |
|---|---|---|
| `bp_walk` | window of 4,231 or 4,233 cycles; 448 loads (64 next pointers and 384 payload words) and 384 stores in `.pools`, in every window; total 4,500,984 cycles | same window and counts; total 4,502,909 cycles |
| `bp_api` | 307,288 cycles | 344,994 cycles |
| `bp_switch` | 9,499,697 cycles | 14,331,013 cycles |
| `bp_irq` | median 101, 99th percentile 142, maximum 144 cycles | median 100, 99th percentile 141, maximum 144 cycles |
| `bp_jitter` | 1,667 to 1,830 cycles, jitter 163, 0 missed | 2,069 to 2,207 cycles, jitter 138, 0 missed |

Two runs of `bp_walk` give the same marker lines in the retire log. `scripts/analyze.py` and the `threadx-bench` target are still to do, as is the run with `RAM_WAIT=2`, which needs `notes/t5-q2.md` first.

What `bp_jitter` measures, for the thread of priority 1 that sleeps until its next release:

```
time ------------------------------------------------------------>

thread  asleep ...........|  ready  |  job running  |  asleep ...
                          ^         ^               ^
                      deadline   thread starts   mtime is read
                          |<------- one sample ----->|
```

The deadline is the `mtimecmp` value at which the waking tick is due (`hwtimer_deadline`). The delay varies because `allocate` and `release` of the thread of priority 3 switch interrupts off for a moment.

## Stage 0, item 7: the runs for P0 and P1 (2027-01-01)

`results/faults-expected.csv` was committed before the first run, and `make -C 5-soc threadx-faults` refuses to run when it is not. The new pieces:

| Piece | What it does |
|---|---|
| `threadx-faults` (`5-soc/Makefile`) | builds the 12 cases and the 31 builds of C13 (`-DK=<k>`) and runs each on `Vsim` through `scripts/fault-run.sh`; the rows go to `results/faults.csv` and are compared with the predictions |
| `threadx-bench` | builds and runs `bp_walk` with `+retire-log`, then `scripts/walk-check.py` checks every window |
| `scripts/fault-run.sh` | `run` turns the exit code and the last line of one case into the outcome (`TAG` needs the address that `expect` printed and mcause 7, 5 for the load of C6), `merge` replaces the rows of a configuration, `compare` lists the cells that differ from the predictions |
| `scripts/walk-check.py` | each window of the retire log must hold 64 next-pointer loads, 384 payload loads and 384 stores in `.pools` |

| | `p0` | `p1` |
|---|---|---|
| cases run | 43 | 43 |
| `MISSED` | 39 | 38 |
| `API` | 0 | 3 (C9, C11, C12: `TX_PTR_ERROR`, `api: 0x3`) |
| `CRASH` | 4 (C2, C5, C11, C12) | 2 (C2, C5) |
| as predicted | 43 of 43 | 43 of 43 |
| `bp_walk` | 1,000 windows of 4,231 to 4,233 cycles, 0 with a wrong count; 4,500,984 cycles | same windows; 4,502,909 cycles |

The two crashes of `p1` and the four of `p0` end in `trap:` and exit 63, as predicted. Their mcause is 4 (load address misaligned) for C2, C5 and C12, because the address read from the corrupted word is not a multiple of 4, and 5 (load access fault) for C11. A `compare` run against a file with the outcomes changed lists the differences, so the 43 of 43 is not a check that cannot fail.

`make test-all` (five tasks: 116, 141, 44, 60 and 70 tests, none failed) and `make -C 5-soc act4` (101 tests in 10 suites) both pass after the changes of items 3 to 7, and `pdvdemo` prints the same under `p0` and `p1`, so the pass conditions of Stage 0 hold.
