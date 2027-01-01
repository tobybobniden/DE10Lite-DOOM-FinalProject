/* fw_main.c - L2 rv32im bare-metal back end for doomgeneric (replaces pc_main.c).
 *
 * Shares de10_time.h and keymap.h with the PC build; video: i_video_de10.c (indexed VRAM, replaces upstream i_video.c).
 * Build flags: -DCMAP256 -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 [-DDE10_DETERMINISTIC=1]
 *   -DFW_ARGS=',"-timedemo","demo1"'  extra DOOM arguments (compile-time; each preceded by a comma)
 *   -Wl,--wrap=I_Error                the timedemo "error" exit becomes exit status 0
 * Protocol with the simulator / litex_sim: sw/fw/de10_fw.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>

#include "doomgeneric.h"
#include "i_video.h"
#include "doomstat.h"
#include "d_items.h"
#include "de10_time.h"
#include "de10_video.h"
#include "keymap.h"
#include "de10_input.h"
#include "../fw/de10_fw.h"

#ifndef FW_ARGS
#define FW_ARGS
#endif

extern int gametic;

static uint32_t g_frames_drawn;               /* DG_DrawFrame calls completed */
static de10_clock_t g_fixed_clock;           /* shared deterministic clock formula */
static uint32_t g_sleeps_without_frame;               /* consecutive sleeps without a frame (hang guard) */

#define FRAME_INFO ((volatile uint32_t *)(uintptr_t)DE10_FW_FRAME_INFO_ADDR)

/* ---- timing ---------------------------------------------------------------------- */

static uint64_t read_uptime_cycles(void) __attribute__((unused));
static uint64_t read_uptime_cycles(void)
{
    uint32_t high_word, low_word;
    REG32(CSR_TIMER0_UPTIME_LATCH) = 1;
    high_word = REG32(CSR_TIMER0_UPTIME_CYCLES_HI);
    low_word = REG32(CSR_TIMER0_UPTIME_CYCLES_LO);
    return ((uint64_t)high_word << 32) | low_word;
}

uint32_t DG_GetTicksMs(void)
{
#if defined(DE10_DETERMINISTIC) && DE10_DETERMINISTIC
    return de10_clock_ms(&g_fixed_clock);
#else
    return de10_cycles_to_ms(read_uptime_cycles(), DE10_SYS_CLK_HZ);
#endif
}

void DG_SleepMs(uint32_t ms)
{
#if defined(DE10_DETERMINISTIC) && DE10_DETERMINISTIC
    (void)ms;
    de10_clock_on_sleep(&g_fixed_clock);
    if (++g_sleeps_without_frame > 1000000u) {
        printf("fw_main: deterministic clock stalled\n");
        fflush(stdout);
        de10_fw_exit(2);
    }
#else
    uint64_t end = read_uptime_cycles() + (uint64_t)ms * (DE10_SYS_CLK_HZ / 1000u);
    while (read_uptime_cycles() < end) { }
#endif
}

#ifdef DE10_BENCH
#include "de10_bench.h"
#endif

void DG_Init(void)
{
    int ok = de10_input_init(DG_GetTicksMs());
    printf("input: ADXL345 %s\n", ok ? "found (tilt enabled)" : "absent (KEY/SW only)");
#ifdef DE10_BENCH
    de10_bench();
#endif
}
void DG_SetWindowTitle(const char *title) { (void)title; }
int DG_GetKey(int *pressed, unsigned char *key)
{
    de10_input_poll(DG_GetTicksMs());
    return de10_input_get_key(pressed, key);
}

/* ---- video ----------------------------------------------------------------------- */

/* The picture is the 8-bit index buffer itself (VRAM or, in COPY mode, the SDRAM buffer copied to VRAM by
 * I_FinishUpdate in i_video_de10.c) plus the hardware palette written by I_SetPalette.  No RGB565 conversion and no
 * L2 flush are needed any more (the former flush_l2_cache() pushed the write-back L2 out to SDRAM for the VGA DMA). */
extern uint8_t de10_palette_rgb[768];

/* ---- snapshot for tools/mirror.py ------------------------------------------------- */

#define MIRROR_REQUEST ((volatile uint32_t *)(uintptr_t)DE10_FW_MIRROR_ADDR)

static uint32_t g_mirror_copy_cycles __attribute__((unused));   /* cost of the last mirror snapshot */

static void copy_frame_for_mirror(void)
{
    /* The host writes SDRAM behind the D$ back: flush it (VexRiscv instruction) before reading the request word. */
    __asm__ volatile (".word 0x500F\n nop\n nop\n nop\n nop\n nop" ::: "memory");
    if (MIRROR_REQUEST[0] != 1u) return;
#ifdef DE10_PROFILE
    g_mirror_copy_cycles = de10_prof_now();
#endif
    memcpy((void *)(uintptr_t)(DE10_FW_MIRROR_ADDR + 16u), I_VideoBuffer, DE10_SOURCE_WIDTH * DE10_SOURCE_HEIGHT);
    __asm__ volatile ("" ::: "memory");
    MIRROR_REQUEST[0] = 2u;
#ifdef DE10_PROFILE
    g_mirror_copy_cycles = de10_prof_now() - g_mirror_copy_cycles;
#endif
}

extern uint32_t de10_wait_cycles, de10_copy_cycles;

#if defined(DE10_PROFILE) && defined(DE10_RECORD)
uint32_t de10_prof[DE10_PROF_SLOTS];

/* Play recording, one 8-word entry per frame: end time, gametic, game logic, 3D view, input bits, tilt x|y,
 * tilt directions, mirror snapshot cycles.  60000 frames (about half an hour).  Read by tools/l5_record.py. */
#define DE10_RECORD_N 60000u
static void record_frame_timing(void)
{
    volatile uint32_t *log_header = (volatile uint32_t *)(uintptr_t)DE10_FW_PERF_ADDR;
    volatile uint32_t *log_entry = log_header + 1 + 8u * ((g_frames_drawn - 1u) % DE10_RECORD_N);
    int x, y, x_direction, y_direction, i;
    de10_input_tilt(&x, &y, &x_direction, &y_direction);
    log_entry[0] = de10_prof_now();
    log_entry[1] = (uint32_t)gametic;
    log_entry[2] = de10_prof[0];
    log_entry[3] = de10_prof[1];
    log_entry[4] = de10_input_bits();
    log_entry[5] = ((uint32_t)x & 0xFFFFu) | ((uint32_t)y << 16);
    log_entry[6] = (uint32_t)(x_direction + 1) | (uint32_t)(y_direction + 1) << 4;
    log_entry[7] = g_mirror_copy_cycles;
    g_mirror_copy_cycles = 0;
    for (i = 0; i < DE10_PROF_SLOTS; i++) de10_prof[i] = 0;
    log_header[0] = g_frames_drawn;
}
#elif defined(DE10_PROFILE)
uint32_t de10_prof[DE10_PROF_SLOTS];

/* One 8-word entry per frame: end time, gametic, the DE10_PROF slots, vblank wait.  Read by tools/l5_prof.py. */
static void record_frame_timing(void)
{
    volatile uint32_t *log_header = (volatile uint32_t *)(uintptr_t)DE10_FW_PERF_ADDR;
    volatile uint32_t *log_entry = log_header + 1 + 8u * ((g_frames_drawn - 1u) % DE10_FW_PERF_ENTRIES);
    int i;
    log_entry[0] = de10_prof_now();
    log_entry[1] = (uint32_t)gametic;
    for (i = 0; i < DE10_PROF_SLOTS; i++) {
        log_entry[2 + i] = de10_prof[i];
        de10_prof[i] = 0;
    }
    log_entry[7] = de10_wait_cycles;
    log_header[0] = g_frames_drawn;
}
#else
static void record_frame_timing(void)
{
    volatile uint32_t *log_header = (volatile uint32_t *)(uintptr_t)DE10_FW_PERF_ADDR;
    volatile uint32_t *log_entry = log_header + 1 + 3u * ((g_frames_drawn - 1u) % DE10_FW_PERF_ENTRIES);
    REG32(CSR_TIMER0_UPTIME_LATCH) = 1;
    log_entry[0] = REG32(CSR_TIMER0_UPTIME_CYCLES_LO);
    log_entry[1] = de10_wait_cycles;
    log_entry[2] = de10_copy_cycles;
    log_header[0] = g_frames_drawn;
}
#endif

/* ---- LED dot matrices: left = health, right = ammo of the weapon in hand ------------- */

/* Up to 499 on 8x8 (health reaches 200, bullets 400 with the backpack).  Bit 7 of a row byte is the left column, row 7
 * the top.  Rows 5..1 show the last two digits in a 3x5 font; the top row shows the hundreds as one dot each, and from
 * 100 on the tens digit is kept even when it is 0 (105 = one dot + "05"). */
static void show_number_on_matrix(uintptr_t rows_0_3_reg, uintptr_t rows_4_7_reg, int value)
{
    static const uint16_t digit_glyphs[10] = {       /* 15 bits, top row in bits 14..12 */
        0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF
    };
    uint8_t rows[8] = { 0 };
    int y;
    if (value >= 0) {
        int hundreds, last_two_digits;
        if (value > 499) value = 499;
        hundreds = value / 100;
        last_two_digits = value % 100;
        rows[7] = (uint8_t)(0xAAu & (0xFF00u >> (2 * hundreds)));
        for (y = 0; y < 5; y++) {
            unsigned shift = 12u - 3u * (unsigned)y;
            if (value >= 10) rows[5 - y] |= (uint8_t)(((digit_glyphs[last_two_digits / 10] >> shift) & 7u) << 5);
            rows[5 - y] |= (uint8_t)(((digit_glyphs[last_two_digits % 10] >> shift) & 7u) << 1);
        }
    }
    REG32(rows_0_3_reg) = (uint32_t)rows[0] | (uint32_t)rows[1] << 8 | (uint32_t)rows[2] << 16 | (uint32_t)rows[3] << 24;
    REG32(rows_4_7_reg) = (uint32_t)rows[4] | (uint32_t)rows[5] << 8 | (uint32_t)rows[6] << 16 | (uint32_t)rows[7] << 24;
}

static void update_status_matrices(void)
{
    const player_t *player = &players[consoleplayer];
    ammotype_t ammo_type = weaponinfo[player->readyweapon].ammo;
    show_number_on_matrix(CSR_INPUT_MATRIX1_ROWS_0_3, CSR_INPUT_MATRIX1_ROWS_4_7, player->health);
    show_number_on_matrix(CSR_INPUT_MATRIX0_ROWS_0_3, CSR_INPUT_MATRIX0_ROWS_4_7, ammo_type < NUMAMMO ? player->ammo[ammo_type] : -1);
}

void DG_DrawFrame(void)
{
    g_frames_drawn++;
    de10_clock_on_frame(&g_fixed_clock);
    g_sleeps_without_frame = 0;

    FRAME_INFO[0] = DE10_FW_FRAME_INFO_MAGIC;
    FRAME_INFO[1] = (uint32_t)(uintptr_t)I_VideoBuffer;
    FRAME_INFO[2] = (uint32_t)(uintptr_t)de10_palette_rgb;
    FRAME_INFO[3] = (uint32_t)gametic;
    __asm__ volatile ("" ::: "memory");        /* all VRAM stores precede the marker */
    REG32(CSR_CTRL_SCRATCH) = g_frames_drawn;          /* frame boundary marker */
    record_frame_timing();
    update_status_matrices();
    copy_frame_for_mirror();
    de10_input_frame();                         /* one ADXL345 read per frame (after the marker: not in the frame cost) */
}

/* ---- timedemo exit ------------------------------------------------------------------ */
void __real_I_Error(char *error, ...);

void __wrap_I_Error(char *error, ...)
{
    char message[512];
    va_list args;
    va_start(args, error);
    vsnprintf(message, sizeof message, error, args);
    va_end(args);
    if (strncmp(message, "timed ", 6) == 0) {
        printf("TIMEDEMO RESULT: %s (frames drawn: %u)\n", message, (unsigned)g_frames_drawn);
        fflush(stdout);
        de10_fw_exit(0);
    }
    __real_I_Error("%s", message);
}

void fw_run_init_array(void);

int main(void)
{
    static char *doom_argv[] = { "doom", "-iwad", "doom1.wad" FW_ARGS, NULL };
    int doom_argc = (int)(sizeof doom_argv / sizeof doom_argv[0]) - 1;
    REG32(CSR_INPUT_HEX_STATUS) = DE10_STATUS_RUNNING;
    doomgeneric_Create(doom_argc, doom_argv);
    for (;;) doomgeneric_Tick();
    return 0;
}
