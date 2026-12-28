#include <furi.h>
#include <gui/gui.h>
#include <input/input.h>
#include <storage/storage.h>
#include <stdlib.h>
#include <string.h>

#define W 128
#define H 64
#define SIZE (W * H / 8)
#define SAVE_PATH EXT_PATH("pixelart.bin")

typedef struct {
    uint8_t px[SIZE];
    int x, y;
    bool pen;
    FuriMutex* mutex;
} App;

static bool get_px(App* a, int x, int y) {
    return a->px[(y * W + x) / 8] & (1 << (x % 8));
}

static void toggle_px(App* a, int x, int y) {
    a->px[(y * W + x) / 8] ^= (1 << (x % 8));
}

static void draw_cb(Canvas* c, void* ctx) {
    App* a = ctx;
    furi_mutex_acquire(a->mutex, FuriWaitForever);
    canvas_clear(c);
    for(int y = 0; y < H; y++)
        for(int x = 0; x < W; x++)
            if(get_px(a, x, y)) canvas_draw_dot(c, x, y);
    canvas_draw_frame(c, a->x - 1, a->y - 1, 3, 3);
    if(a->pen) canvas_draw_dot(c, 1, 1);
    furi_mutex_release(a->mutex);
}

static void input_cb(InputEvent* e, void* ctx) {
    furi_message_queue_put((FuriMessageQueue*)ctx, e, 0);
}

static void load(App* a) {
    Storage* s = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(s);
    if(storage_file_open(f, SAVE_PATH, FSAM_READ, FSOM_OPEN_EXISTING))
        storage_file_read(f, a->px, SIZE);
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
}

static void save(App* a) {
    Storage* s = furi_record_open(RECORD_STORAGE);
    File* f = storage_file_alloc(s);
    if(storage_file_open(f, SAVE_PATH, FSAM_WRITE, FSOM_CREATE_ALWAYS))
        storage_file_write(f, a->px, SIZE);
    storage_file_close(f);
    storage_file_free(f);
    furi_record_close(RECORD_STORAGE);
}

int32_t pixelart_main(void* p) {
    UNUSED(p);
    App* a = malloc(sizeof(App));
    memset(a, 0, sizeof(App));
    a->x = W / 2;
    a->y = H / 2;
    a->mutex = furi_mutex_alloc(FuriMutexTypeNormal);
    load(a);

    FuriMessageQueue* q = furi_message_queue_alloc(8, sizeof(InputEvent));
    ViewPort* vp = view_port_alloc();
    view_port_draw_callback_set(vp, draw_cb, a);
    view_port_input_callback_set(vp, input_cb, q);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, vp, GuiLayerFullscreen);

    InputEvent e;
    bool run = true;
    while(run && furi_message_queue_get(q, &e, FuriWaitForever) == FuriStatusOk) {
        furi_mutex_acquire(a->mutex, FuriWaitForever);
        if(e.type == InputTypeShort || e.type == InputTypeRepeat) {
            switch(e.key) {
            case InputKeyUp: if(a->y > 0) a->y--; break;
            case InputKeyDown: if(a->y < H - 1) a->y++; break;
            case InputKeyLeft: if(a->x > 0) a->x--; break;
            case InputKeyRight: if(a->x < W - 1) a->x++; break;
            case InputKeyOk:
                if(e.type == InputTypeShort) toggle_px(a, a->x, a->y);
                break;
            case InputKeyBack:
                if(e.type == InputTypeShort) run = false;
                break;
            default: break;
            }
            if(a->pen && e.key != InputKeyOk && e.key != InputKeyBack && !get_px(a, a->x, a->y))
                toggle_px(a, a->x, a->y);
        } else if(e.type == InputTypeLong && e.key == InputKeyOk) {
            a->pen = !a->pen;
        }
        furi_mutex_release(a->mutex);
        view_port_update(vp);
    }

    save(a);
    gui_remove_view_port(gui, vp);
    furi_record_close(RECORD_GUI);
    view_port_free(vp);
    furi_message_queue_free(q);
    furi_mutex_free(a->mutex);
    free(a);
    return 0;
}
