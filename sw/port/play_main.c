/* play_main.c - interactive "virtual DE10-Lite" front end for doomgeneric (SDL2 window).
 *
 * Shows what the board will look like and how it will feel:
 *   - video goes through the shared de10_video.c path (12-bit palette, 2x scale, 640x480 with black bars),
 *     i.e. exactly the pixels the VGA DAC will get;
 *   - input emulates the board: arrows = tilt, Z = KEY0, X = KEY1, number keys toggle SW0..SW9
 *     (switches are levels, mapped through keymap.h like the firmware);
 *   - --fps N caps presented frames to the expected board frame rate (default 25, from the L3 bench;
 *     0 = uncapped).  Game time still runs at 35 tics/s, as on the board.
 *
 * Not used by any verification layer; it is a demo / feel check only (no L-level claim).
 * Build: make -C sw play  (needs libsdl2-dev).  Run: build/l1/doom_play -iwad wad/doom1.wad
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <SDL.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "i_video.h"
#include "de10_video.h"
#include "keymap.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static SDL_Window   *g_window;
static SDL_Renderer *g_renderer;
static SDL_Texture  *g_texture;
static uint16_t g_screen[DE10_SCREEN_WIDTH * DE10_SCREEN_HEIGHT];
static uint32_t g_argb[DE10_SCREEN_WIDTH * DE10_SCREEN_HEIGHT];   /* RGB565 -> ARGB8888: GL renderers under WSLg show RGB565 as black */
static unsigned g_shot_frame;                     /* DE10_PLAY_SHOT=N:PATH  read back frame N from the renderer */
static const char *g_shot_path;
static uint8_t  g_palette[768];

static double   g_fps_cap = 25.0;
static uint64_t g_next_frame;      /* SDL perf counter deadline for the next present */
static unsigned g_switches;              /* SW9..SW0 state, 1 = on */
static unsigned g_buttons;             /* bit0 KEY0, bit1 KEY1 held (shown in the title) */
static unsigned g_frames, g_fps_frames;
static uint32_t g_fps_t0;
static double   g_fps_shown;

#define QUEUE_SIZE 256
static struct { int pressed; unsigned char key; } g_queue[QUEUE_SIZE];
static int g_queue_head, g_queue_tail;

static void queue_push(int pressed, unsigned char key)
{
    int n = (g_queue_tail + 1) % QUEUE_SIZE;
    if (n == g_queue_head || !key) return;
    g_queue[g_queue_tail].pressed = pressed; g_queue[g_queue_tail].key = key; g_queue_tail = n;
}

static unsigned char board_key(const char *name) { return de10_key_from_name(name); }

static void update_title(void)
{
    char t[160], sw[11];
    int i;
    for (i = 0; i < 10; i++) sw[i] = (g_switches >> (9 - i)) & 1u ? '1' : '0';
    sw[10] = 0;
    snprintf(t, sizeof t, "virtual DE10-Lite DOOM | %.1f fps (cap %s) | KEY0 %s KEY1 %s | SW9..0 %s",
             g_fps_shown, g_fps_cap > 0 ? (g_fps_cap == 25.0 ? "25" : "custom") : "off",
             (g_buttons & 1u) ? "[ON]" : "off", (g_buttons & 2u) ? "[ON]" : "off", sw);
    SDL_SetWindowTitle(g_window, t);
}

static void handle_key(const SDL_KeyboardEvent *e)
{
    int down = e->type == SDL_KEYDOWN;
    SDL_Keycode k = e->keysym.sym;
    if (getenv("DE10_PLAY_DEBUG"))
        fprintf(stderr, "play: key %s sym=0x%x scancode=%d\n", e->type == SDL_KEYDOWN ? "down" : "up",
                (unsigned)e->keysym.sym, (int)e->keysym.scancode);
    if (e->repeat) return;
    switch (k) {
    /* tilt (ADXL345 emulation): de10_input maps tilt to arrow keys */
    case SDLK_UP:    queue_push(down, KEY_UPARROW); return;
    case SDLK_DOWN:  queue_push(down, KEY_DOWNARROW); return;
    case SDLK_LEFT:  queue_push(down, KEY_LEFTARROW); return;
    case SDLK_RIGHT: queue_push(down, KEY_RIGHTARROW); return;
    /* push buttons */
    case SDLK_z: queue_push(down, board_key("KEY0")); g_buttons = down ? g_buttons | 1u : g_buttons & ~1u; update_title(); return;
    case SDLK_x: queue_push(down, board_key("KEY1")); g_buttons = down ? g_buttons | 2u : g_buttons & ~2u; update_title(); return;
    /* PC shortcuts (not on the board), so menus are usable without flipping switches */
    case SDLK_RETURN: queue_push(down, KEY_ENTER); return;
    case SDLK_ESCAPE: queue_push(down, KEY_ESCAPE); return;
    case SDLK_y: queue_push(down, 'y'); return;
    case SDLK_F11:
        if (down) {
            Uint32 fs = SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
            SDL_SetWindowFullscreen(g_window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        return;
    default: break;
    }
    if (down && k >= SDLK_0 && k <= SDLK_9) {   /* toggle a slide switch */
        char name[4];
        int n = (int)(k - SDLK_0);
        g_switches ^= 1u << n;
        snprintf(name, sizeof name, "SW%d", n);
        queue_push((g_switches >> n) & 1u, board_key(name));
        update_title();
    }
}

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) exit(0);
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) handle_key(&e.key);
    }
}

void DG_Init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); exit(1); }
    g_window = SDL_CreateWindow("virtual DE10-Lite DOOM", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             DE10_SCREEN_WIDTH * 3 / 2, DE10_SCREEN_HEIGHT * 3 / 2, SDL_WINDOW_RESIZABLE);
    /* WSLg's OpenGL renderer presents an all-black window (frame data verified correct), so default
     * to SDL's software renderer; set SDL_RENDER_DRIVER=opengl to try the GPU path. */
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, getenv("SDL_RENDER_DRIVER") ? getenv("SDL_RENDER_DRIVER") : "software");
    g_renderer = SDL_CreateRenderer(g_window, -1, 0);
    if (!g_renderer) g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_SOFTWARE);
    if (!g_window || !g_renderer) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); exit(1); }
    SDL_RenderSetLogicalSize(g_renderer, DE10_SCREEN_WIDTH, DE10_SCREEN_HEIGHT);
    {
        SDL_RendererInfo ri;
        if (SDL_GetRendererInfo(g_renderer, &ri) == 0) fprintf(stderr, "play: SDL renderer %s\n", ri.name);
    }
    {
        const char *shot = getenv("DE10_PLAY_SHOT");
        const char *colon = shot ? strchr(shot, ':') : NULL;
        if (colon) { g_shot_frame = (unsigned)strtoul(shot, NULL, 10); g_shot_path = colon + 1; }
    }
    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, DE10_SCREEN_WIDTH, DE10_SCREEN_HEIGHT);
    g_fps_t0 = SDL_GetTicks();
    g_next_frame = SDL_GetPerformanceCounter();
    update_title();
}

void DG_DrawFrame(void)
{
    de10_palette_from_doom(colors, g_palette);
    de10_video_render((const uint8_t *)DG_ScreenBuffer, g_palette, g_screen);
    {
        int i;
        for (i = 0; i < DE10_SCREEN_WIDTH * DE10_SCREEN_HEIGHT; i++) {
            uint8_t r, g, b;
            de10_rgb565_to_rgb8(g_screen[i], &r, &g, &b);
            g_argb[i] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
    }
    SDL_UpdateTexture(g_texture, NULL, g_argb, DE10_SCREEN_WIDTH * 4);
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, g_texture, NULL, NULL);

    if (g_fps_cap > 0) {   /* hold the frame until the board would have finished it */
        uint64_t f = SDL_GetPerformanceFrequency(), now = SDL_GetPerformanceCounter();
        g_next_frame += (uint64_t)((double)f / g_fps_cap);
        if (g_next_frame > now) SDL_Delay((Uint32)((g_next_frame - now) * 1000u / f));
        else g_next_frame = now;
    }
    g_frames++; g_fps_frames++;
    if (g_shot_path && g_frames == g_shot_frame) {   /* what the renderer actually drew, for checking */
        int w, h;
        uint8_t *rgb;
        {   /* also the source frame before SDL, to tell renderer problems from game-side ones */
            char p[600];
            static uint8_t src[DE10_SCREEN_WIDTH * DE10_SCREEN_HEIGHT * 3];
            int i;
            for (i = 0; i < DE10_SCREEN_WIDTH * DE10_SCREEN_HEIGHT; i++)
                de10_rgb565_to_rgb8(g_screen[i], &src[i * 3], &src[i * 3 + 1], &src[i * 3 + 2]);
            snprintf(p, sizeof p, "%s.src.png", g_shot_path);
            stbi_write_png(p, DE10_SCREEN_WIDTH, DE10_SCREEN_HEIGHT, 3, src, DE10_SCREEN_WIDTH * 3);
        }
        SDL_RenderSetLogicalSize(g_renderer, 0, 0);   /* read the whole window, not the logical 640x480 */
        SDL_GetRendererOutputSize(g_renderer, &w, &h);
        rgb = (uint8_t *)malloc((size_t)w * (size_t)h * 3u);
        if (SDL_RenderReadPixels(g_renderer, NULL, SDL_PIXELFORMAT_RGB24, rgb, w * 3) == 0)
            stbi_write_png(g_shot_path, w, h, 3, rgb, w * 3);
        else fprintf(stderr, "play: read back failed: %s\n", SDL_GetError());
        fprintf(stderr, "play: frame %u -> %s (%dx%d)\n", g_frames, g_shot_path, w, h);
        exit(0);
    }
    SDL_RenderPresent(g_renderer);
    pump();

    {
        uint32_t t = SDL_GetTicks();
        if (t - g_fps_t0 >= 1000u) {
            g_fps_shown = g_fps_frames * 1000.0 / (t - g_fps_t0);
            g_fps_frames = 0; g_fps_t0 = t;
            update_title();
        }
    }
}

void DG_SleepMs(uint32_t ms) { SDL_Delay(ms); }
uint32_t DG_GetTicksMs(void) { return SDL_GetTicks(); }

int DG_GetKey(int *pressed, unsigned char *key)
{
    pump();
    if (g_queue_head == g_queue_tail) return 0;
    *pressed = g_queue[g_queue_head].pressed; *key = g_queue[g_queue_head].key;
    g_queue_head = (g_queue_head + 1) % QUEUE_SIZE;
    return 1;
}

void DG_SetWindowTitle(const char *title) { (void)title; }

int main(int argc, char **argv)
{
    char **doom_argv = (char **)malloc(sizeof(char *) * (size_t)(argc + 1));
    int doom_argc = 0, i;
    for (i = 0; i < argc; i++) {
        if (i > 0 && !strcmp(argv[i], "--fps") && i + 1 < argc) g_fps_cap = atof(argv[++i]);
        else doom_argv[doom_argc++] = argv[i];
    }
    doom_argv[doom_argc] = NULL;
    doomgeneric_Create(doom_argc, doom_argv);
    for (;;) doomgeneric_Tick();
    return 0;
}
