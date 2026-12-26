// Fast rotated content for LVGL 8.
//
// LVGL's own transform_angle re-renders and rotates every pixel through a
// layer on each redraw, which is far too slow on the ESP32-S3. Instead the
// upright content lives on a hidden screen. When it changes we render it once
// into a buffer (lv_snapshot), copy the pixels rotated by 90/180/270 degrees
// into a second buffer and show that as a plain image. Touches on the image
// are mapped back into the upright frame and sent to the hidden widgets.
#include "ui.h"
#include "theme.h"
#include <stdlib.h>
#include <string.h>

namespace {

struct RotView {
    lv_obj_t    *img;         // visible, rotated
    lv_obj_t    *root;        // hidden, upright
    lv_obj_t    *pressed;     // hidden widget under the finger
    lv_img_dsc_t dsc;
    uint8_t     *up_buf;
    uint8_t     *rot_buf;
    uint32_t     up_size;
    int16_t      cw, ch;      // upright size
    int16_t      rot;
    bool         dirty;       // something inside changed
    uint8_t      n_areas;     // what changed, relative to root
    lv_area_t    areas[6];
    bool         long_sent;
};

constexpr int MAX_VIEWS = 12;
RotView     *s_views[MAX_VIEWS];
lv_obj_t    *s_hidden_scr;
lv_timer_t  *s_timer;
lv_obj_t    *s_only;         // while set, only this view's root is re-rendered
uint32_t     s_generation;    // changes whenever a view is deleted

constexpr int PX = sizeof(lv_color_t);

void mark(RotView &v, const lv_area_t &abs)
{
    lv_area_t r;
    lv_obj_get_coords(v.root, &r);
    lv_area_t a = {(lv_coord_t)(abs.x1 - r.x1), (lv_coord_t)(abs.y1 - r.y1),
                   (lv_coord_t)(abs.x2 - r.x1), (lv_coord_t)(abs.y2 - r.y1)};
    if (!v.dirty) v.n_areas = 0;
    v.dirty = true;
    // Keep separate rectangles (a life row and a commander row far apart
    // would join into most of the panel); merge only overlapping ones.
    for (int i = 0; i < v.n_areas; i++) {
        if (_lv_area_is_on(&v.areas[i], &a)) { _lv_area_join(&v.areas[i], &v.areas[i], &a); return; }
    }
    if (v.n_areas < 6) { v.areas[v.n_areas++] = a; return; }
    _lv_area_join(&v.areas[5], &v.areas[5], &a);
}

void mark_all(RotView &v)
{
    v.areas[0] = {0, 0, (lv_coord_t)(v.cw - 1), (lv_coord_t)(v.ch - 1)};
    v.n_areas = 1;
    v.dirty = true;
}

// The root gets the piece of the parent's background that is behind it, so the
// rounded corners don't show. Backgrounds are plain or fade from top to bottom.
void paint_root(RotView &v)
{
    lv_obj_t *p = lv_obj_get_parent(v.img);
    const lv_color_t a = lv_obj_get_style_bg_color(p, 0), b = lv_obj_get_style_bg_grad_color(p, 0);
    const bool fade = lv_obj_get_style_bg_grad_dir(p, 0) == LV_GRAD_DIR_VER;
    lv_obj_set_style_bg_color(v.root, a, 0);
    lv_obj_set_style_bg_grad_dir(v.root, LV_GRAD_DIR_NONE, 0);
    if (!fade) return;
    lv_obj_update_layout(p);
    const int h = lv_obj_get_height(p), y = v.img->coords.y1 - p->coords.y1;
    if (h <= 0) return;
    auto at = [&](int yy) { return lv_color_mix(b, a, (uint8_t)LV_CLAMP(0, yy * 255 / h, 255)); };
    const lv_color_t top = at(y), bottom = at(y + v.dsc.header.h);
    const bool back = v.rot >= 180;          // the card's start is at the lower end of the screen
    lv_obj_set_style_bg_color(v.root, back ? bottom : top, 0);
    lv_obj_set_style_bg_grad_color(v.root, back ? top : bottom, 0);
    lv_obj_set_style_bg_grad_dir(v.root, v.rot % 180 ? LV_GRAD_DIR_HOR : LV_GRAD_DIR_VER, 0);
}

// Re-renders only v.area of the upright content into up_buf (like
// lv_snapshot, but keeping the rest of the buffer), rotates just that
// rectangle into the image and invalidates only that part of the screen.
void render_area(RotView &v, const lv_area_t &want)
{
    lv_area_t full = {0, 0, (lv_coord_t)(v.cw - 1), (lv_coord_t)(v.ch - 1)};
    lv_area_t rel;
    if (!_lv_area_intersect(&rel, &want, &full)) return;

    lv_obj_update_layout(v.root);
    lv_area_t root_a;
    lv_obj_get_coords(v.root, &root_a);
    lv_area_t clip = {(lv_coord_t)(root_a.x1 + rel.x1), (lv_coord_t)(root_a.y1 + rel.y1),
                      (lv_coord_t)(root_a.x1 + rel.x2), (lv_coord_t)(root_a.y1 + rel.y2)};

    lv_disp_t *disp = lv_obj_get_disp(v.root);
    lv_disp_drv_t driver;
    lv_disp_drv_init(&driver);
    driver.hor_res = 1024;
    driver.ver_res = 1024;
    lv_disp_t fake;
    lv_memset_00(&fake, sizeof(fake));
    fake.driver = &driver;
    lv_draw_ctx_t *ctx = (lv_draw_ctx_t *)lv_mem_alloc(disp->driver->draw_ctx_size);
    if (!ctx) return;
    disp->driver->draw_ctx_init(&driver, ctx);
    driver.draw_ctx = ctx;
    ctx->clip_area = &clip;
    ctx->buf_area = &root_a;
    ctx->buf = v.up_buf;
    lv_disp_t *ori = _lv_refr_get_disp_refreshing();
    _lv_refr_set_disp_refreshing(&fake);
    lv_obj_redraw(ctx, v.root);
    _lv_refr_set_disp_refreshing(ori);
    disp->driver->draw_ctx_deinit(&driver, ctx);
    lv_mem_free(ctx);

    // Rotate the changed rectangle: upright (u,v) -> image (X,Y)
    const lv_color_t *src = (const lv_color_t *)v.up_buf;
    lv_color_t *dst = (lv_color_t *)v.rot_buf;
    int cw = v.cw, ch = v.ch;
    int iw = (v.rot % 180 == 0) ? cw : ch;           // image width
    lv_area_t out;
    for (int y = rel.y1; y <= rel.y2; y++) {
        const lv_color_t *s = src + y * cw;
        for (int x = rel.x1; x <= rel.x2; x++) {
            int X, Y;
            switch (v.rot) {
            case 90:  X = ch - 1 - y; Y = x; break;
            case 270: X = y; Y = cw - 1 - x; break;
            case 0:   X = x; Y = y; break;
            default:  X = cw - 1 - x; Y = ch - 1 - y; break;
            }
            dst[Y * iw + X] = s[x];
        }
    }
    switch (v.rot) {
    case 90:  out = {(lv_coord_t)(ch - 1 - rel.y2), rel.x1, (lv_coord_t)(ch - 1 - rel.y1), rel.x2}; break;
    case 0:   out = rel; break;
    case 270: out = {rel.y1, (lv_coord_t)(cw - 1 - rel.x2), rel.y2, (lv_coord_t)(cw - 1 - rel.x1)}; break;
    default:  out = {(lv_coord_t)(cw - 1 - rel.x2), (lv_coord_t)(ch - 1 - rel.y2), (lv_coord_t)(cw - 1 - rel.x1), (lv_coord_t)(ch - 1 - rel.y1)}; break;
    }
    lv_area_t img_a;
    lv_obj_get_coords(v.img, &img_a);
    lv_area_move(&out, img_a.x1, img_a.y1);
    lv_obj_invalidate_area(v.img, &out);
}

void render(RotView &v)
{
    v.dirty = false;
    for (int i = 0; i < v.n_areas; i++) render_area(v, v.areas[i]);
    v.n_areas = 0;
}

void timer_cb(lv_timer_t *)
{
    for (RotView *v : s_views)
        if (v && v->dirty && (!s_only || v->root == s_only)) render(*v);
}

// Screen point -> absolute point in the upright (hidden) frame.
lv_point_t to_upright(const RotView &v, lv_point_t p)
{
    lv_area_t a;
    lv_obj_get_coords(v.img, &a);
    int X = p.x - a.x1, Y = p.y - a.y1, u, w;
    switch (v.rot) {
    case 90:  u = Y; w = v.ch - 1 - X; break;
    case 270: u = v.cw - 1 - Y; w = X; break;
    case 0:   u = X; w = Y; break;
    default:  u = v.cw - 1 - X; w = v.ch - 1 - Y; break;
    }
    lv_area_t r;
    lv_obj_get_coords(v.root, &r);
    return lv_point_t{(lv_coord_t)(r.x1 + u), (lv_coord_t)(r.y1 + w)};
}

lv_obj_t *hit(RotView &v)
{
    lv_indev_t *in = lv_indev_get_act();
    if (!in) return nullptr;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    lv_point_t q = to_upright(v, p);
    return lv_indev_search_obj(v.root, &q);
}

// Sends an event to a hidden widget. Returns false if that deleted the view.
bool forward(lv_obj_t *target, lv_event_code_t code)
{
    uint32_t gen = s_generation;
    lv_event_send(target, code, nullptr);
    return gen == s_generation;
}

// Only buttons show a pressed look: each look change costs a re-render, and
// the big +/- tap areas already give feedback by changing the number.
void set_pressed(RotView &v, lv_obj_t *obj)
{
    if (v.pressed == obj) return;
    if (v.pressed && lv_obj_has_state(v.pressed, LV_STATE_PRESSED)) {
        lv_obj_clear_state(v.pressed, LV_STATE_PRESSED);
        ui_rot_dirty(v.pressed);
    }
    v.pressed = obj;
    if (obj && (lv_obj_check_type(obj, &lv_btn_class) || lv_obj_has_flag(obj, LV_OBJ_FLAG_USER_1))) {
        lv_obj_add_state(obj, LV_STATE_PRESSED);
        ui_rot_dirty(obj);
    }
}

void img_event(lv_event_t *e)
{
    RotView &v = *(RotView *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_PRESSED:
        v.long_sent = false;
        set_pressed(v, hit(v));   // not forwarded: lv_obj would set the pressed state itself
        break;
    case LV_EVENT_PRESSING:
        if (v.pressed && hit(v) != v.pressed) set_pressed(v, nullptr);   // slid off: cancel
        break;
    case LV_EVENT_LONG_PRESSED:
    case LV_EVENT_LONG_PRESSED_REPEAT:
        if (v.pressed) {
            v.long_sent = true;
            forward(v.pressed, code);
        }
        break;
    case LV_EVENT_RELEASED: {
        lv_obj_t *t = v.pressed;
        bool was_long = v.long_sent;
        set_pressed(v, nullptr);
        if (!t || hit(v) != t) break;
        if (!was_long && !forward(t, LV_EVENT_SHORT_CLICKED)) return;
        if (!forward(t, LV_EVENT_CLICKED)) return;
        break;
    }
    case LV_EVENT_PRESS_LOST:
        set_pressed(v, nullptr);
        break;
    case LV_EVENT_DELETE:
        for (RotView *&slot : s_views)
            if (slot == &v) slot = nullptr;
        if (s_only == v.root) s_only = nullptr;
        s_generation++;
        lv_obj_del(v.root);
        free(v.up_buf);
        free(v.rot_buf);
        delete &v;
        break;
    default:
        break;
    }
}

}  // namespace

lv_obj_t *ui_rotated_box(lv_obj_t *parent, int x, int y, int w, int h, int rot)
{
    if (rot != 90 && rot != 180 && rot != 270) {
        lv_obj_t *o = lv_obj_create(parent);
        theme::plain(o);
        lv_obj_set_size(o, w, h);
        lv_obj_set_pos(o, x, y);
        return o;
    }
    if (!s_hidden_scr) {
        s_hidden_scr = lv_obj_create(nullptr);
        theme::plain(s_hidden_scr);
        s_timer = lv_timer_create(timer_cb, 10, nullptr);
    }
    bool side = rot != 180;
    int cw = side ? h : w, ch = side ? w : h;

    RotView *v = new RotView{};
    v->rot = (int16_t)rot;
    v->cw = (int16_t)cw;
    v->ch = (int16_t)ch;
    v->up_size = (uint32_t)cw * ch * PX;
    v->up_buf = (uint8_t *)malloc(v->up_size);
    v->rot_buf = (uint8_t *)malloc(v->up_size);

    // Upright content: a background-colored root (so rounded corners blend
    // with the screen) holding the card the caller fills in.
    v->root = lv_obj_create(s_hidden_scr);
    theme::plain(v->root);
    lv_obj_set_size(v->root, cw, ch);
    lv_obj_set_pos(v->root, 0, 0);
    lv_obj_set_style_bg_opa(v->root, LV_OPA_COVER, 0);
    lv_obj_t *card = lv_obj_create(v->root);
    theme::plain(card);
    lv_obj_set_size(card, cw, ch);

    v->dsc.header.always_zero = 0;
    v->dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    v->dsc.header.w = w;
    v->dsc.header.h = h;
    v->dsc.data_size = v->up_size;
    v->dsc.data = v->rot_buf;
    memset(v->rot_buf, 0, v->up_size);

    v->img = lv_img_create(parent);
    lv_obj_set_pos(v->img, x, y);
    lv_obj_set_size(v->img, w, h);
    lv_obj_add_flag(v->img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(v->img, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_img_set_src(v->img, &v->dsc);
    lv_obj_add_event_cb(v->img, img_event, LV_EVENT_ALL, v);
    paint_root(*v);

    mark_all(*v);
    for (RotView *&slot : s_views)
        if (!slot) { slot = v; break; }
    return card;
}

void ui_rot_dirty(lv_obj_t *obj)
{
    if (!obj) return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    lv_area_increase(&a, 4, 4);          // pressed buttons can draw slightly outside
    for (lv_obj_t *o = obj; o; o = lv_obj_get_parent(o))
        for (RotView *v : s_views)
            if (v && v->root == o) { mark(*v, a); return; }
}

void ui_rot_turn(lv_obj_t *obj_inside, int rot)
{
    for (lv_obj_t *o = obj_inside; o; o = lv_obj_get_parent(o))
        for (RotView *v : s_views)
            if (v && v->root == o) {
                if (v->rot % 180 || rot % 180 || v->rot == rot) return;   // the same size either way
                set_pressed(*v, nullptr);
                v->rot = (int16_t)rot;
                paint_root(*v);
                mark_all(*v);
                return;
            }
}

void ui_rot_only(lv_obj_t *obj_inside)
{
    s_only = nullptr;
    for (lv_obj_t *o = obj_inside; o; o = lv_obj_get_parent(o))
        for (RotView *v : s_views)
            if (v && v->root == o) { s_only = o; return; }
}
