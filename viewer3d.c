#include <furi.h>
#include <gui/gui.h>
#include <input/input.h>
#include <math.h>

typedef struct { float x, y, z; } Vec3;
typedef struct { uint8_t a, b; } Edge;
typedef struct {
    const char* name;
    const Vec3* v;
    const Edge* e;
    uint8_t nv, ne;
} Model;

static const Vec3 cube_v[] = {
    {-.6f,-.6f,-.6f}, {.6f,-.6f,-.6f}, {.6f,.6f,-.6f}, {-.6f,.6f,-.6f},
    {-.6f,-.6f,.6f},  {.6f,-.6f,.6f},  {.6f,.6f,.6f},  {-.6f,.6f,.6f}};
static const Edge cube_e[] = {
    {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};

static const Vec3 pyr_v[] = {
    {0,-.8f,0}, {-.65f,.5f,-.65f}, {.65f,.5f,-.65f}, {.65f,.5f,.65f}, {-.65f,.5f,.65f}};
static const Edge pyr_e[] = {{0,1},{0,2},{0,3},{0,4},{1,2},{2,3},{3,4},{4,1}};

static const Vec3 oct_v[] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static const Edge oct_e[] = {
    {0,2},{0,3},{0,4},{0,5},{1,2},{1,3},{1,4},{1,5},{2,4},{4,3},{3,5},{5,2}};

static const Model models[] = {
    {"Cube", cube_v, cube_e, COUNT_OF(cube_v), COUNT_OF(cube_e)},
    {"Pyramid", pyr_v, pyr_e, COUNT_OF(pyr_v), COUNT_OF(pyr_e)},
    {"Octahedron", oct_v, oct_e, COUNT_OF(oct_v), COUNT_OF(oct_e)},
};

typedef struct {
    float ax, ay;
    uint8_t model, zoom;
    bool paused;
    FuriMutex* mutex;
} State;

static void draw_cb(Canvas* canvas, void* ctx) {
    State* s = ctx;
    furi_mutex_acquire(s->mutex, FuriWaitForever);

    const Model* m = &models[s->model];
    const float scale[] = {14.f, 19.f, 23.f};
    float sx = sinf(s->ax), cx = cosf(s->ax), sy = sinf(s->ay), cy = cosf(s->ay);
    int32_t px[8], py[8];

    for(uint8_t i = 0; i < m->nv; i++) {
        Vec3 p = m->v[i];
        float x = p.x * cy + p.z * sy;
        float z = -p.x * sy + p.z * cy;
        float y = p.y * cx - z * sx;
        z = p.y * sx + z * cx;
        float f = scale[s->zoom] * 4.f / (4.f + z); /* perspective */
        px[i] = 64 + (int32_t)(x * f);
        py[i] = 32 + (int32_t)(y * f);
        /* keep points on screen */
        if(py[i] < 0) py[i] = 0;
        if(py[i] > 63) py[i] = 63;
    }

    canvas_clear(canvas);
    for(uint8_t i = 0; i < m->ne; i++) {
        canvas_draw_line(canvas, px[m->e[i].a], py[m->e[i].a], px[m->e[i].b], py[m->e[i].b]);
    }
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 0, 8, m->name);
    if(s->paused) canvas_draw_str(canvas, 0, 63, "Pause");

    furi_mutex_release(s->mutex);
}

static void input_cb(InputEvent* event, void* ctx) {
    furi_message_queue_put((FuriMessageQueue*)ctx, event, 0);
}

int32_t viewer3d_app(void* p) {
    UNUSED(p);
    State s = {.zoom = 1, .mutex = furi_mutex_alloc(FuriMutexTypeNormal)};
    FuriMessageQueue* queue = furi_message_queue_alloc(8, sizeof(InputEvent));
    ViewPort* vp = view_port_alloc();
    view_port_draw_callback_set(vp, draw_cb, &s);
    view_port_input_callback_set(vp, input_cb, queue);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, vp, GuiLayerFullscreen);

    InputEvent ev;
    bool running = true;
    while(running) {
        bool got = furi_message_queue_get(queue, &ev, 50) == FuriStatusOk;
        furi_mutex_acquire(s.mutex, FuriWaitForever);
        if(got) {
            if(ev.key == InputKeyBack) {
                if(ev.type == InputTypeShort || ev.type == InputTypeLong) running = false;
            } else if(ev.key == InputKeyOk) {
                if(ev.type == InputTypeShort) s.model = (s.model + 1) % COUNT_OF(models);
                if(ev.type == InputTypeLong) s.paused = !s.paused;
            } else if(ev.type == InputTypeShort) {
                s.zoom = (s.zoom + 1) % 3; /* any direction key */
            }
        }
        if(!s.paused) {
            s.ax += 0.03f;
            s.ay += 0.05f;
        }
        furi_mutex_release(s.mutex);
        view_port_update(vp);
    }

    gui_remove_view_port(gui, vp);
    furi_record_close(RECORD_GUI);
    view_port_free(vp);
    furi_message_queue_free(queue);
    furi_mutex_free(s.mutex);
    return 0;
}
