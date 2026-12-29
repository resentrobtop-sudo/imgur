#include <furi.h>
#include <gui/gui.h>
#include <input/input.h>
#include <storage/storage.h>
#include <stdio.h>
#include <string.h>

#define W 128
#define H 64
#define DIR_PATH "/ext/apps_data/pixelgen"

enum { StyleSprites, StyleCaves, StyleMaze, StyleSky, StyleAutomaton, StyleCount };
static const char* const names[StyleCount] = {"Sprites", "Caves", "Maze", "Night city", "Automaton"};

typedef struct {
    uint8_t img[W * H / 8]; // XBM: 16 байт в строке, младший бит слева
    uint32_t seed, rng;
    uint8_t style;
    char msg[32];
    FuriMutex* mutex;
} Gen;

static uint32_t rnd(Gen* g, uint32_t n) {
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng % n;
}

static void px(uint8_t* b, int x, int y, bool on) {
    if(x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t m = 1 << (x & 7);
    if(on) b[y * 16 + x / 8] |= m;
    else b[y * 16 + x / 8] &= ~m;
}

static bool get(const uint8_t* b, int x, int y) {
    if(x < 0 || y < 0 || x >= W || y >= H) return true;
    return b[y * 16 + x / 8] & (1 << (x & 7));
}

static void box(uint8_t* b, int x, int y, int w, int h, bool on) {
    for(int i = 0; i < w; i++)
        for(int j = 0; j < h; j++) px(b, x + i, y + j, on);
}

static void sprites(Gen* g) {
    for(int cy = 0; cy < 2; cy++)
        for(int cx = 0; cx < 4; cx++)
            for(int y = 0; y < 8; y++)
                for(int x = 0; x < 4; x++)
                    if(rnd(g, 100) < 48) {
                        box(g->img, cx * 32 + 4 + x * 3, cy * 32 + 4 + y * 3, 3, 3, true);
                        box(g->img, cx * 32 + 4 + (7 - x) * 3, cy * 32 + 4 + y * 3, 3, 3, true);
                    }
}

static void caves(Gen* g) {
    for(int y = 0; y < H; y++)
        for(int x = 0; x < W; x++) px(g->img, x, y, rnd(g, 100) < 47);
    uint8_t prev[W * H / 8];
    for(int it = 0; it < 4; it++) {
        memcpy(prev, g->img, sizeof(prev));
        for(int y = 0; y < H; y++)
            for(int x = 0; x < W; x++) {
                int n = 0;
                for(int dy = -1; dy <= 1; dy++)
                    for(int dx = -1; dx <= 1; dx++) n += get(prev, x + dx, y + dy);
                px(g->img, x, y, n >= 5);
            }
    }
}

static void maze(Gen* g) {
    for(int y = 0; y < H; y += 8)
        for(int x = 0; x < W; x += 8) {
            bool d = rnd(g, 2);
            for(int i = 0; i < 8; i++) px(g->img, x + i, y + (d ? i : 7 - i), true);
        }
}

static void sky(Gen* g) {
    for(int i = 0; i < 70; i++) px(g->img, rnd(g, W), rnd(g, 40), true);
    int mx = 10 + rnd(g, 108);
    for(int y = -7; y <= 7; y++)
        for(int x = -7; x <= 7; x++)
            if(x * x + y * y <= 49) px(g->img, mx + x, 11 + y, (x - 4) * (x - 4) + y * y > 36);
    for(int x = 0; x < W;) {
        int w = 8 + rnd(g, 12), h = 12 + rnd(g, 30);
        box(g->img, x, H - h, w, h, true);
        for(int wy = H - h + 3; wy < H - 2; wy += 5)
            for(int wx = x + 2; wx < x + w - 2; wx += 4)
                if(rnd(g, 3) == 0) box(g->img, wx, wy, 2, 2, false);
        x += w + 1;
    }
}

static void automaton(Gen* g) {
    static const uint8_t rules[] = {30, 45, 73, 90, 105, 110, 150};
    uint8_t r = rules[rnd(g, sizeof(rules))];
    for(int x = 0; x < W; x++) px(g->img, x, 0, rnd(g, 8) == 0);
    for(int y = 1; y < H; y++)
        for(int x = 0; x < W; x++) {
            int n = get(g->img, (x + W - 1) % W, y - 1) << 2 |
                    (get(g->img, x, y - 1) ? 2 : 0) |
                    (get(g->img, (x + 1) % W, y - 1) ? 1 : 0);
            px(g->img, x, y, (r >> n) & 1);
        }
}

static void generate(Gen* g) {
    static void (*const fn[StyleCount])(Gen*) = {sprites, caves, maze, sky, automaton};
    memset(g->img, 0, sizeof(g->img));
    g->rng = g->seed ? g->seed : 1;
    fn[g->style](g);
    snprintf(g->msg, sizeof(g->msg), "%s", names[g->style]);
}

static void save(Gen* g) {
    char path[80];
    snprintf(path, sizeof(path), DIR_PATH "/img%u_%lu.xbm", g->style, (unsigned long)g->seed);
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_common_mkdir(storage, "/ext/apps_data");
    storage_common_mkdir(storage, DIR_PATH);
    File* f = storage_file_alloc(storage);
    bool ok = storage_file_open(f, path, FSAM_WRITE, FSOM_CREATE_ALWAYS);
    if(ok) {
        const char* head = "#define img_width 128\n#define img_height 64\n"
                           "static unsigned char img_bits[] = {\n";
        ok = storage_file_write(f, head, strlen(head)) == strlen(head);
        char hex[8];
        for(size_t i = 0; ok && i < sizeof(g->img); i++) {
            int n = snprintf(hex, sizeof(hex), "0x%02x,%s", g->img[i], i % 16 == 15 ? "\n" : "");
            ok = storage_file_write(f, hex, n) == (size_t)n;
        }
        if(ok) ok = storage_file_write(f, "};\n", 3) == 3;
    }
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
    snprintf(g->msg, sizeof(g->msg), ok ? "Saved" : "SD error");
}

static void draw_cb(Canvas* canvas, void* ctx) {
    Gen* g = ctx;
    furi_mutex_acquire(g->mutex, FuriWaitForever);
    canvas_clear(canvas);
    canvas_draw_xbm(canvas, 0, 0, W, H, g->img);
    if(g->msg[0]) {
        canvas_set_color(canvas, ColorWhite);
        canvas_draw_box(canvas, 0, 53, 70, 11);
        canvas_set_color(canvas, ColorBlack);
        canvas_draw_str(canvas, 2, 62, g->msg);
    }
    furi_mutex_release(g->mutex);
}

static void input_cb(InputEvent* e, void* ctx) {
    furi_message_queue_put(ctx, e, FuriWaitForever);
}

int32_t pixelgen_app(void* p) {
    UNUSED(p);
    Gen* g = malloc(sizeof(Gen));
    memset(g, 0, sizeof(Gen));
    g->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    g->seed = furi_get_tick();
    generate(g);

    FuriMessageQueue* q = furi_message_queue_alloc(8, sizeof(InputEvent));
    ViewPort* vp = view_port_alloc();
    view_port_draw_callback_set(vp, draw_cb, g);
    view_port_input_callback_set(vp, input_cb, q);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, vp, GuiLayerFullscreen);

    InputEvent e;
    while(furi_message_queue_get(q, &e, FuriWaitForever) == FuriStatusOk) {
        if(e.type != InputTypeShort && e.type != InputTypeLong) continue;
        if(e.key == InputKeyBack) break;
        furi_mutex_acquire(g->mutex, FuriWaitForever);
        if(e.key == InputKeyOk && e.type == InputTypeLong) {
            save(g);
        } else {
            if(e.key == InputKeyUp || e.key == InputKeyRight)
                g->style = (g->style + 1) % StyleCount;
            else if(e.key == InputKeyDown || e.key == InputKeyLeft)
                g->style = (g->style + StyleCount - 1) % StyleCount;
            g->seed = g->seed * 1664525u + furi_get_tick() + 1013904223u;
            generate(g);
        }
        furi_mutex_release(g->mutex);
        view_port_update(vp);
    }

    gui_remove_view_port(gui, vp);
    view_port_free(vp);
    furi_record_close(RECORD_GUI);
    furi_message_queue_free(q);
    furi_mutex_free(g->mutex);
    free(g);
    return 0;
}
