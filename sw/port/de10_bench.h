/* de10_bench.h - cycles per memory access on the board, printed at start-up when built with -DDE10_BENCH.
 * Each figure is one access in a run of 8 identical instructions, loop overhead subtracted. */
#define BENCH_N 2048u
#define BENCH8(insn) insn insn insn insn insn insn insn insn

#define BENCH_LOOP(body, base, stride)                                                     \
    ({                                                                                     \
        uint32_t address_ = (uint32_t)(base), count_ = BENCH_N, value_ = 0, start_;                         \
        start_ = de10_prof_now();                                                             \
        __asm__ volatile ("1:\n" body "addi %0, %0, " stride "\n addi %1, %1, -1\n"        \
                          "bnez %1, 1b" : "+r"(address_), "+r"(count_), "+r"(value_) :: "memory");      \
        de10_prof_now() - start_;                                                             \
    })

/* 8 KB of SRAM walked line by line: twice the D$, so every load misses. */
#define BENCH_SRAM_MISS()                                                                  \
    ({                                                                                     \
        uint32_t total_ = 0, done_;                                                               \
        for (done_ = 0; done_ < BENCH_N; done_ += 256u) {                                           \
            uint32_t address_ = 0x10000000u, count_ = 256u, value_, start_ = de10_prof_now();               \
            __asm__ volatile ("1:\n lw %2, 0(%0)\n addi %0, %0, 32\n addi %1, %1, -1\n"       \
                              "bnez %1, 1b" : "+r"(address_), "+r"(count_), "=r"(value_) :: "memory");   \
            total_ += de10_prof_now() - start_;                                                   \
        }                                                                                  \
        total_;                                                                                \
    })

/* Write and read back 16 MB of unused heap with four patterns: SDRAM errors show up after a clock change. */
static void de10_memtest(void)
{
    volatile uint32_t *memory = (volatile uint32_t *)(uintptr_t)0x42000000u;
    static const uint32_t seeds[4] = { 0x00000000u, 0xFFFFFFFFu, 0x9E3779B9u, 0x5A5A5A5Au };
    uint32_t bad_words = 0, pattern, i;
    for (pattern = 0; pattern < 4; pattern++) {
        for (i = 0; i < 0x400000u; i++) memory[i] = seeds[pattern] ^ (i * 0x01000193u);
        __asm__ volatile (".word 0x500F\n nop\n nop\n nop\n nop\n nop" ::: "memory");   /* flush D$ */
        for (i = 0; i < 0x400000u; i++) bad_words += memory[i] != (seeds[pattern] ^ (i * 0x01000193u));
    }
    printf("memtest: 4 x 16 MB, %u bad words\n", (unsigned)bad_words);
}

static void de10_bench(void)
{
    static uint32_t buf[16384] __attribute__((aligned(32)));       /* 64 KiB of SDRAM */
    static const struct { const char *name; uint32_t which; } rows[] = {
        { "screen byte store", 0 }, { "screen word store", 1 }, { "sdram word store", 2 }, { "sram word store", 3 },
        { "sdram load, cached", 4 }, { "sram load", 5 }, { "screen load", 6 }, { "sdram load, miss", 7 }, { "sram load, miss", 8 },
    };
    uint32_t empty, cycles = 0;
    unsigned i;
    de10_memtest();
    empty = BENCH_LOOP("", buf, "0");
    for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        switch (rows[i].which) {
        case 0: cycles = BENCH_LOOP(BENCH8("sb %2, 0(%0)\n"), VRAM_BASE, "0"); break;
        case 1: cycles = BENCH_LOOP(BENCH8("sw %2, 0(%0)\n"), VRAM_BASE, "0"); break;
        case 2: cycles = BENCH_LOOP(BENCH8("sw %2, 0(%0)\n"), buf, "0"); break;
        case 3: cycles = BENCH_LOOP(BENCH8("sw %2, 0(%0)\n"), 0x10001000u, "0"); break;
        case 4: cycles = BENCH_LOOP(BENCH8("lw %2, 0(%0)\n"), buf, "0"); break;
        case 5: cycles = BENCH_LOOP(BENCH8("lw %2, 0(%0)\n"), 0x10001000u, "0"); break;
        case 6: cycles = BENCH_LOOP(BENCH8("lw %2, 0(%0)\n"), VRAM_BASE, "0"); break;
        case 7: cycles = BENCH_LOOP("lw %2, 0(%0)\n", buf, "32"); break;     /* one new line each time */
        case 8: cycles = BENCH_SRAM_MISS(); break;
        }
        cycles = (cycles - empty) * 10u / (BENCH_N * (rows[i].which >= 7 ? 1u : 8u));
        printf("bench: %-20s %u.%u cycles\n", rows[i].name, (unsigned)(cycles / 10u), (unsigned)(cycles % 10u));
    }
}
