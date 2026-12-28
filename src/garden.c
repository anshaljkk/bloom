#include "bouquet.h"
#include <math.h>
#include <string.h>

static uint32_t hash2i(int x, int y, uint32_t seed) {
    uint32_t h = (uint32_t)(x * 374761393 + y * 668265263) ^ (seed * 2246822519u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static double hash2f(int x, int y, uint32_t seed) {
    return (double)(hash2i(x, y, seed) & 0xFFFFu) / 65535.0;
}

static const double ISO_OX = 320.0;
static const double ISO_OY = 250.0;
static const double TILE_W = 24.0;
static const double TILE_H = 12.0;
static const double BLOCK_H = 18.0;

typedef struct {
    double x, y;
} Pt2;

static Pt2 proj_world(double bx, double by, double bz) {
    Pt2 p;

    double persp = 1.0 + bz * 0.018;
    p.x = ISO_OX + bx * TILE_W * persp;
    p.y = ISO_OY + bz * TILE_H - by * BLOCK_H;
    return p;
}

typedef enum {
    BLK_GRASS = 0,
    BLK_MOSS,
    BLK_STONE,
    BLK_MOSS_STONE,
    BLK_WOOD,
    BLK_HEDGE,
    BLK_WATER,
    BLK_DIRT_PATH
} BlockType;

static RGB sample_block_tex(BlockType type, int face, int u, int v, uint32_t seed) {

    u &= 15;
    v &= 15;
    double n = hash2f(u, v, seed + (uint32_t)(face * 17));
    double n2 = hash2f(u >> 1, v >> 1, seed + 91u);

    switch (type) {
    case BLK_GRASS:
        if (face == 0) {
            RGB base = (n < 0.25) ? rgb_make(46, 108, 52)
                     : (n < 0.65) ? rgb_make(58, 126, 62)
                     : (n < 0.90) ? rgb_make(70, 140, 68)
                                  : rgb_make(84, 152, 74);
            if (n2 > 0.78) base = rgb_mix(base, rgb_make(96, 164, 82), 0.28);
            return base;
        } else {

            int overhang = 3 + (int)(hash2f(u, 0, seed + 7u) * 3.2);
            if (v < overhang) {
                if (v == 0) return rgb_make(68, 134, 62);
                if (v == overhang - 1) return rgb_make(32, 78, 36);
                return (n < 0.5) ? rgb_make(48, 104, 48) : rgb_make(58, 118, 54);
            }
            RGB dirt = (n < 0.30) ? rgb_make(82, 56, 40)
                     : (n < 0.70) ? rgb_make(100, 70, 48)
                     : (n < 0.92) ? rgb_make(112, 80, 56)
                                  : rgb_make(68, 48, 36);

            if (hash2f(u, v, seed + 333u) > 0.95) dirt = rgb_make(110, 114, 112);
            return face == 2 ? rgb_scale(dirt, 0.80) : dirt;
        }

    case BLK_MOSS:
        if (face == 0) {
            RGB c = (n < 0.35) ? rgb_make(40, 96, 48)
                  : (n < 0.75) ? rgb_make(54, 116, 56)
                               : rgb_make(76, 138, 66);
            return c;
        } else {
            RGB c = (n < 0.45) ? rgb_make(36, 82, 42)
                  : (n < 0.85) ? rgb_make(48, 100, 48)
                               : rgb_make(64, 116, 56);
            return face == 2 ? rgb_scale(c, 0.78) : c;
        }

    case BLK_STONE:
    case BLK_MOSS_STONE: {

        int mortar = ((v % 5 == 0) || ((u + (v / 5) * 4) % 7 == 0));
        RGB st = mortar ? rgb_make(58, 66, 70)
               : (n < 0.30) ? rgb_make(88, 96, 100)
               : (n < 0.75) ? rgb_make(106, 114, 118)
                            : rgb_make(124, 132, 136);
        if (type == BLK_MOSS_STONE) {
            double m = hash2f(u / 2, v / 2, seed + 505u);
            if (m > 0.58 || (face == 0 && n > 0.72)) {
                st = rgb_mix(st, rgb_make(56, 116, 62), 0.72);
            }
        }
        return face == 2 ? rgb_scale(st, 0.78) : (face == 1 ? rgb_scale(st, 0.88) : st);
    }

    case BLK_WOOD: {
        int grain = ((u + (int)(n * 2.0)) % 4 == 0);
        RGB w = grain ? rgb_make(68, 46, 32)
              : (n < 0.5) ? rgb_make(88, 60, 42)
                          : rgb_make(102, 70, 48);
        return face == 2 ? rgb_scale(w, 0.78) : w;
    }

    case BLK_HEDGE: {

        RGB lf = (n < 0.22) ? rgb_make(20, 56, 34)
               : (n < 0.55) ? rgb_make(32, 82, 46)
               : (n < 0.85) ? rgb_make(46, 108, 56)
                            : rgb_make(66, 132, 68);
        return face == 2 ? rgb_scale(lf, 0.76) : (face == 1 ? rgb_scale(lf, 0.88) : lf);
    }

    case BLK_DIRT_PATH: {
        RGB p = (n < 0.35) ? rgb_make(118, 92, 66)
              : (n < 0.75) ? rgb_make(134, 106, 76)
                           : rgb_make(146, 118, 86);
        return p;
    }

    default:
        return rgb_make(40, 100, 120);
    }
}

static double lantern_falloff(double px, double py, double lx, double ly, double radius, double boost) {
    double dx = px - lx;
    double dy = py - ly;
    double d = sqrt(dx * dx + dy * dy);
    if (d >= radius) return 0.0;
    double f = 1.0 - d / radius;
    return f * f * (0.48 + 0.16 * boost);
}

static void draw_block(Framebuffer *fb, double bx, double by, double bz,
                       double bw, double bh, double bd,
                       BlockType type, uint32_t seed,
                       double lx, double ly, double lantern_boost,
                       int draw_top, int draw_front, int draw_left, int draw_right,
                       double z_bias) {
    Pt2 t00 = proj_world(bx,      by + bh, bz);
    Pt2 t10 = proj_world(bx + bw, by + bh, bz);
    Pt2 t11 = proj_world(bx + bw, by + bh, bz + bd);
    Pt2 t01 = proj_world(bx,      by + bh, bz + bd);

    Pt2 b01 = proj_world(bx,      by,      bz + bd);
    Pt2 b11 = proj_world(bx + bw, by,      bz + bd);
    Pt2 b00 = proj_world(bx,      by,      bz);
    Pt2 b10 = proj_world(bx + bw, by,      bz);

    RGB warm_col = rgb_make(255, 206, 116);
    float z_top = (float)(z_bias + bz * 12.0 + by * 2.0 + 0.8);
    float z_front = (float)(z_bias + (bz + bd) * 12.0 + by * 2.0 + 0.4);

    if (draw_top) {
        int y0 = (int)floor(t00.y);
        int y1 = (int)ceil(t11.y);
        if (y0 < 0) y0 = 0;
        if (y1 >= fb->h) y1 = fb->h - 1;
        for (int y = y0; y <= y1; y++) {
            double vfrac = (t11.y - t00.y) > 0.1 ? clampd((y + 0.5 - t00.y) / (t11.y - t00.y), 0.0, 1.0) : 0.0;
            double xl = lerpd(t00.x, t01.x, vfrac);
            double xr = lerpd(t10.x, t11.x, vfrac);
            int ix0 = (int)floor(xl);
            int ix1 = (int)ceil(xr);
            if (ix0 < 0) ix0 = 0;
            if (ix1 >= fb->w) ix1 = fb->w - 1;
            int tv = (int)(vfrac * 15.99);
            for (int x = ix0; x <= ix1; x++) {
                double ufrac = (xr - xl) > 0.1 ? clampd((x + 0.5 - xl) / (xr - xl), 0.0, 1.0) : 0.0;
                int tu = (int)(ufrac * 15.99);
                RGB c = sample_block_tex(type, 0, tu, tv, seed);

                if (tv == 15) c = rgb_scale(c, 1.10);
                if (tv == 0)  c = rgb_scale(c, 0.86);

                double lf = lantern_falloff(x, y, lx, ly, 165.0, lantern_boost);
                if (lf > 0.005) c = rgb_mix(c, warm_col, lf * 0.62);
                fb_put_px(fb, x, y, z_top, c);
            }
        }
    }

    if (draw_front) {
        int x0 = (int)floor(t01.x);
        int x1 = (int)ceil(t11.x);
        int y0 = (int)floor(t01.y);
        int y1 = (int)ceil(b01.y);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= fb->w) x1 = fb->w - 1;
        if (y1 >= fb->h) y1 = fb->h - 1;
        double span_x = t11.x - t01.x;
        double span_y = b01.y - t01.y;
        for (int y = y0; y <= y1; y++) {
            double vfrac = span_y > 0.1 ? clampd((y + 0.5 - t01.y) / span_y, 0.0, 1.0) : 0.0;
            int tv = (int)(vfrac * 15.99);

            double ao = lerpd(1.0, 0.78, vfrac * vfrac);
            for (int x = x0; x <= x1; x++) {
                double ufrac = span_x > 0.1 ? clampd((x + 0.5 - t01.x) / span_x, 0.0, 1.0) : 0.0;
                int tu = (int)(ufrac * 15.99);
                RGB c = sample_block_tex(type, 1, tu, tv, seed);
                c = rgb_scale(c, ao);
                double lf = lantern_falloff(x, y, lx, ly, 150.0, lantern_boost);
                if (lf > 0.005) c = rgb_mix(c, warm_col, lf * 0.44);
                fb_put_px(fb, x, y, z_front, c);
            }
        }
    }

    if (draw_left) {
        int y0 = (int)floor(t00.y);
        int y1 = (int)ceil(b01.y);
        if (y0 < 0) y0 = 0;
        if (y1 >= fb->h) y1 = fb->h - 1;
        double minx = t01.x < t00.x ? t01.x : t00.x;
        double maxx = t01.x > t00.x ? t01.x : t00.x;
        int ix0 = (int)floor(minx);
        int ix1 = (int)ceil(maxx);
        if (ix0 < 0) ix0 = 0;
        if (ix1 >= fb->w) ix1 = fb->w - 1;
        for (int x = ix0; x <= ix1; x++) {
            double uf = (maxx - minx) > 0.1 ? clampd((x + 0.5 - minx) / (maxx - minx), 0.0, 1.0) : 0.0;
            double yt = lerpd(t01.y, t00.y, uf);
            double yb = lerpd(b01.y, b00.y, uf);
            int iy0 = (int)floor(yt);
            int iy1 = (int)ceil(yb);
            if (iy0 < 0) iy0 = 0;
            if (iy1 >= fb->h) iy1 = fb->h - 1;
            int tu = (int)(uf * 15.99);
            for (int y = iy0; y <= iy1; y++) {
                double vf = (yb - yt) > 0.1 ? clampd((y + 0.5 - yt) / (yb - yt), 0.0, 1.0) : 0.0;
                int tv = (int)(vf * 15.99);
                RGB c = sample_block_tex(type, 2, tu, tv, seed);
                fb_put_px(fb, x, y, z_front - 0.1f, rgb_scale(c, 0.85));
            }
        }
    }

    if (draw_right) {
        double minx = t10.x < t11.x ? t10.x : t11.x;
        double maxx = t10.x > t11.x ? t10.x : t11.x;
        int ix0 = (int)floor(minx);
        int ix1 = (int)ceil(maxx);
        if (ix0 < 0) ix0 = 0;
        if (ix1 >= fb->w) ix1 = fb->w - 1;
        for (int x = ix0; x <= ix1; x++) {
            double uf = (maxx - minx) > 0.1 ? clampd((x + 0.5 - minx) / (maxx - minx), 0.0, 1.0) : 0.0;
            double yt = lerpd(t11.y, t10.y, uf);
            double yb = lerpd(b11.y, b10.y, uf);
            int iy0 = (int)floor(yt);
            int iy1 = (int)ceil(yb);
            if (iy0 < 0) iy0 = 0;
            if (iy1 >= fb->h) iy1 = fb->h - 1;
            int tu = (int)(uf * 15.99);
            for (int y = iy0; y <= iy1; y++) {
                double vf = (yb - yt) > 0.1 ? clampd((y + 0.5 - yt) / (yb - yt), 0.0, 1.0) : 0.0;
                int tv = (int)(vf * 15.99);
                RGB c = sample_block_tex(type, 2, tu, tv, seed);
                double lf = lantern_falloff(x, y, lx, ly, 160.0, lantern_boost);
                if (lf > 0.005) c = rgb_mix(c, warm_col, lf * 0.48);
                fb_put_px(fb, x, y, z_front - 0.1f, c);
            }
        }
    }
}

void garden_init(AppState *app) {
    Rng sr;
    rng_seed(&sr, 424242u);
    for (int i = 0; i < MAX_STARS; i++) {
        app->stars[i].x = (float)rng_next(&sr);
        app->stars[i].y = (float)(rng_next(&sr) * 0.54);
        app->stars[i].phase = (float)(rng_next(&sr) * TAU);
        app->stars[i].speed = (float)(0.5 + rng_next(&sr) * 1.4);
        app->stars[i].alpha = (float)(0.38 + rng_next(&sr) * 0.55);
        app->stars[i].big = (rng_next(&sr) < 0.18) ? 1 : 0;
    }

    memset(app->particles, 0, sizeof(app->particles));
    for (int i = 0; i < 30; i++) {
        Particle *p = &app->particles[i];
        p->kind = 0;
        p->x = 70.0 + rng_next(&sr) * 500.0;
        p->y = 110.0 + rng_next(&sr) * 190.0;
        p->vx = (rng_next(&sr) - 0.5) * 9.0;
        p->vy = (rng_next(&sr) - 0.5) * 5.0;
        p->life = rng_next(&sr) * 6.0;
        p->max_life = 4.0 + rng_next(&sr) * 5.0;
        p->phase = rng_next(&sr) * TAU;
        p->size = 0.8 + rng_next(&sr) * 0.9;
        p->color = (rng_next(&sr) < 0.72) ? rgb_make(255, 224, 128) : rgb_make(255, 198, 212);
    }

    for (int i = 30; i < 38; i++) {
        Particle *p = &app->particles[i];
        p->kind = 2;
        p->x = 120.0 + rng_next(&sr) * 400.0;
        p->y = 20.0 + rng_next(&sr) * 260.0;
        p->vx = -6.0 - rng_next(&sr) * 6.0;
        p->vy = 8.0 + rng_next(&sr) * 7.0;
        p->life = rng_next(&sr) * 10.0;
        p->max_life = 12.0;
        p->phase = rng_next(&sr) * TAU;
        p->size = 1.6 + rng_next(&sr) * 0.9;
        p->color = (rng_next(&sr) < 0.55) ? rgb_make(252, 246, 242) : rgb_make(248, 202, 216);
    }

    memset(app->ripples, 0, sizeof(app->ripples));
    app->next_ripple = 0;
    app->last_ripple_t = -5.0;
}

void garden_trigger_ripple(AppState *app, double x, double z, double max_r) {
    Ripple *rp = &app->ripples[app->next_ripple];
    app->next_ripple = (app->next_ripple + 1) % MAX_RIPPLES;
    rp->x = x;
    rp->z = z;
    rp->start_t = app->time;
    rp->dur = 3.2;
    rp->max_r = max_r;
}

void garden_spawn_burst(AppState *app, int count, int celebration) {
    static uint32_t burst_seed = 9001u;
    Rng r;
    rng_seed(&r, burst_seed += 137u);
    int spawned = 0;
    for (int i = 38; i < MAX_PARTICLES && spawned < count; i++) {
        Particle *p = &app->particles[i];
        if (p->life < p->max_life && p->max_life > 0.0) continue;
        p->kind = celebration ? 3 : 1;
        if (celebration) {
            p->x = 180.0 + rng_next(&r) * 280.0;
            p->y = 200.0 + rng_next(&r) * 90.0;
            p->vx = (rng_next(&r) - 0.5) * 32.0;
            p->vy = -18.0 - rng_next(&r) * 28.0;
            p->color = (rng_next(&r) < 0.50) ? rgb_make(255, 224, 134)
                     : (rng_next(&r) < 0.80) ? rgb_make(250, 198, 216)
                                             : rgb_make(255, 250, 244);
            p->size = 1.1 + rng_next(&r) * 1.4;
            p->max_life = 3.2 + rng_next(&r) * 2.8;
        } else {
            p->x = 228.0 + (rng_next(&r) - 0.5) * 60.0;
            p->y = 180.0 + (rng_next(&r) - 0.5) * 40.0;
            p->vx = (rng_next(&r) - 0.5) * 12.0;
            p->vy = -8.0 - rng_next(&r) * 14.0;
            p->color = rgb_make(255, 232, 168);
            p->size = 1.0 + rng_next(&r) * 0.8;
            p->max_life = 2.6 + rng_next(&r) * 2.0;
        }
        p->life = 0.0;
        p->phase = rng_next(&r) * TAU;
        spawned++;
    }
}

void garden_update(AppState *app, double dt) {

    double interval = (app->state == SCENE_YES) ? 1.5 : 2.6;
    if (app->time - app->last_ripple_t > interval) {
        app->last_ripple_t = app->time;
        garden_trigger_ripple(app, 398.0, 272.0, 44.0 + 10.0 * app->joy_boost);
    }

    Rng r;
    rng_seed(&r, (uint32_t)(app->time * 1000.0) + 17u);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &app->particles[i];
        if (p->max_life <= 0.0) continue;
        p->life += dt;
        if (p->kind == 0) {

            p->x += (p->vx + sin(app->time * 0.9 + p->phase) * 7.0) * dt;
            p->y += (p->vy + cos(app->time * 1.1 + p->phase * 1.3) * 5.0) * dt;
            if (p->x < 50.0)  { p->x = 50.0;  p->vx = fabs(p->vx); }
            if (p->x > 590.0) { p->x = 590.0; p->vx = -fabs(p->vx); }
            if (p->y < 95.0)  { p->y = 95.0;  p->vy = fabs(p->vy); }
            if (p->y > 305.0) { p->y = 305.0; p->vy = -fabs(p->vy); }
            if (p->life >= p->max_life) p->life = 0.0;
        } else if (p->kind == 2) {

            p->x += (p->vx + sin(app->time * 1.4 + p->phase) * 11.0) * dt;
            p->y += p->vy * dt;
            if (p->y > 325.0 || p->x < -10.0) {
                p->x = 120.0 + rng_next(&r) * 460.0;
                p->y = -8.0 - rng_next(&r) * 40.0;
            }
        } else {

            p->x += (p->vx + sin(app->time * 2.1 + p->phase) * 6.0) * dt;
            p->y += p->vy * dt;
            p->vy += (p->kind == 3 ? 6.0 : -1.0) * dt;
            p->vx *= (1.0 - 0.35 * dt);
        }
    }

    if (app->state == SCENE_YES && fmod(app->time, 0.45) < dt) {
        garden_spawn_burst(app, 3, 1);
    }
}

static void draw_lily_pad(Framebuffer *fb, double cx, double cy, double rx, double ry,
                          double notch_ang, double z_val, double bloom_p, double lx, double ly,
                          double lantern_boost) {
    double s = ease_out_cubic(bloom_p);
    if (s <= 0.02) return;
    rx *= s;
    ry *= s;
    int x0 = (int)floor(cx - rx - 2);
    int x1 = (int)ceil(cx + rx + 2);
    int y0 = (int)floor(cy - ry - 2);
    int y1 = (int)ceil(cy + ry + 2);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= fb->w) x1 = fb->w - 1;
    if (y1 >= fb->h) y1 = fb->h - 1;

    for (int y = y0; y <= y1; y++) {
        double dy = (y + 0.5 - cy) / ry;
        for (int x = x0; x <= x1; x++) {
            double dx = (x + 0.5 - cx) / rx;
            double d = dx * dx + dy * dy;
            if (d > 1.0) continue;
            double ang = atan2(dy, dx);
            double diff = ang - notch_ang;
            while (diff > PI) diff -= TAU;
            while (diff < -PI) diff += TAU;
            if (fabs(diff) < 0.30) continue;

            double n = hash2f(x / 2, y / 2, 412u);
            RGB col = (d > 0.78) ? rgb_make(30, 80, 40)
                    : (n < 0.40) ? rgb_make(46, 114, 52)
                    : (n < 0.80) ? rgb_make(58, 132, 60)
                                 : rgb_make(72, 148, 68);
            double lf = lantern_falloff(x, y, lx, ly, 150.0, lantern_boost);
            if (lf > 0.01) col = rgb_mix(col, rgb_make(255, 212, 130), lf * 0.36);

            if (y + 1 < fb->h && d > 0.82) {
                fb_blend_px_z(fb, x, y + 1, (float)(z_val - 0.5), rgb_make(12, 34, 46), 0.35);
            }
            fb_put_px(fb, x, y, (float)z_val, col);
        }
    }
}

static void draw_pixel_tuft(Framebuffer *fb, int x, int y, float z, int has_flower, RGB flower_col) {
    RGB g1 = rgb_make(36, 94, 44);
    RGB g2 = rgb_make(62, 136, 60);
    fb_put_px(fb, x, y - 1, z, g1);
    fb_put_px(fb, x, y - 2, z, g2);
    fb_put_px(fb, x - 2, y - 1, z, g1);
    fb_put_px(fb, x - 2, y - 2, z, g2);
    fb_put_px(fb, x + 2, y - 1, z, g1);
    fb_put_px(fb, x + 2, y - 2, z, g2);
    fb_put_px(fb, x - 1, y - 3, z, g2);
    if (has_flower) {
        fb_put_px(fb, x, y - 3, z + 0.1f, flower_col);
        fb_put_px(fb, x - 1, y - 4, z + 0.1f, flower_col);
        fb_put_px(fb, x + 1, y - 4, z + 0.1f, flower_col);
        fb_put_px(fb, x, y - 5, z + 0.1f, flower_col);
        fb_put_px(fb, x, y - 4, z + 0.2f, rgb_make(250, 214, 96));
    }
}

void garden_render(Framebuffer *fb, const AppState *app) {
    double t = app->time;
    double bt = (app->state == SCENE_GATE) ? 0.25 : app->bloom_t;
    double lantern_boost = 0.78 + 0.35 * app->joy_boost;
    double flicker = 0.94 + 0.06 * sin(t * 4.3) + 0.04 * sin(t * 9.7);

    double lx = 500.0;
    double ly = 197.0 + sin(t * 1.35) * 0.7;

    RGB sky_top = rgb_make(11, 22, 34);
    RGB sky_mid = rgb_make(20, 42, 52);
    RGB sky_hor = rgb_mix(rgb_make(40, 68, 66), rgb_make(68, 72, 58), 0.32 + 0.25 * app->joy_boost);
    for (int y = 0; y < fb->h; y++) {
        double v = clampd((double)y / 250.0, 0.0, 1.0);
        RGB c = (v < 0.52) ? rgb_mix(sky_top, sky_mid, v / 0.52)
                           : rgb_mix(sky_mid, sky_hor, (v - 0.52) / 0.48);

        uint32_t row_base = rgb_pack(c);
        for (int x = 0; x < fb->w; x++) {
            fb->pixels[y * fb->w + x] = row_base;
            fb->zbuf[y * fb->w + x] = -1e9f;
        }
    }

    for (int i = 0; i < MAX_STARS; i++) {
        const Star *s = &app->stars[i];
        double tw = 0.52 + 0.48 * pow(sin(t * s->speed + s->phase), 2.0);
        double a = s->alpha * tw * clampd(1.0 - s->y * 1.4, 0.15, 1.0);
        int sx = (int)(s->x * fb->w);
        int sy = (int)(s->y * fb->h);
        RGB sc = rgb_make(238, 242, 232);
        fb_blend_px(fb, sx, sy, sc, a);
        if (s->big && a > 0.55) {
            fb_blend_px(fb, sx - 1, sy, sc, a * 0.40);
            fb_blend_px(fb, sx + 1, sy, sc, a * 0.40);
            fb_blend_px(fb, sx, sy - 1, sc, a * 0.40);
            fb_blend_px(fb, sx, sy + 1, sc, a * 0.40);
        }
    }

    double mx = 86.0, my = 58.0;
    fb_add_glow_circle(fb, mx, my, 58.0, rgb_make(168, 204, 212), 0.16);
    fb_add_glow_circle(fb, mx, my, 28.0, rgb_make(224, 238, 232), 0.24);
    for (int dy = -12; dy <= 12; dy += 2) {
        for (int dx = -12; dx <= 12; dx += 2) {
            if (dx * dx + dy * dy > 130) continue;

            int c2 = (dx - 5) * (dx - 5) + (dy + 3) * (dy + 3);
            RGB mc = (c2 < 96) ? rgb_mix(rgb_make(198, 218, 218), rgb_make(244, 242, 226), 0.25)
                               : rgb_make(246, 244, 228);
            double al = (c2 < 96) ? 0.28 : 0.94;
            fb_fill_rect_blend(fb, (int)mx + dx, (int)my + dy, 2, 2, mc, al);
        }
    }

    double drift = fmod(t * 2.4, 720.0);
    for (int ci = 0; ci < 3; ci++) {
        double cx = fmod((ci * 240.0 + drift + 90.0), 740.0) - 60.0;
        double cy = 66.0 + (ci % 2) * 32.0;
        RGB cc = rgb_make(58, 86, 90);
        fb_fill_rect_blend(fb, (int)cx, (int)cy, 44, 4, cc, 0.22);
        fb_fill_rect_blend(fb, (int)cx + 8, (int)cy - 4, 28, 4, cc, 0.20);
        fb_fill_rect_blend(fb, (int)cx + 14, (int)cy + 4, 20, 2, cc, 0.14);
    }

    for (int x = 0; x < fb->w; x += 8) {
        int h1 = 152 + (int)(sin(x * 0.015 + 0.5) * 14.0 + hash2f(x / 8, 1, 11u) * 12.0);
        for (int y = h1; y < fb->h; y++) {
            fb->pixels[y * fb->w + x] = rgb_pack(rgb_make(16, 36, 34));
            for (int k = 1; k < 8 && x + k < fb->w; k++) {
                fb->pixels[y * fb->w + x + k] = rgb_pack(rgb_make(16, 36, 34));
            }
        }
        int h2 = 178 + (int)(sin(x * 0.022 + 2.1) * 10.0 + hash2f(x / 8, 2, 23u) * 10.0);
        for (int y = h2; y < fb->h; y++) {
            for (int k = 0; k < 8 && x + k < fb->w; k++) {
                fb->pixels[y * fb->w + x + k] = rgb_pack(rgb_make(20, 46, 38));
            }
        }
    }

    fb_add_glow_circle(fb, 320.0, 224.0, 220.0, rgb_make(68, 114, 92), 0.12);

    fb_add_glow_circle(fb, lx, ly, 128.0, rgb_make(255, 186, 88), 0.16 * flicker * lantern_boost);

    fb_add_glow_circle(fb, 232.0, 174.0, 88.0, rgb_make(142, 188, 170), 0.11);

    static const int hedge_l[][3] = {
        { -9, 1, -2 }, { -8, 1, -2 }, { -7, 1, -2 }, { -8, 2, -2 },
        { -9, 1, -1 }, { -8, 1, -1 }, { -9, 2, -1 },
    };
    for (int i = 0; i < (int)(sizeof(hedge_l) / sizeof(hedge_l[0])); i++) {
        draw_block(fb, hedge_l[i][0], hedge_l[i][1] - 0.1, hedge_l[i][2],
                   1.0, 1.0, 1.0, BLK_HEDGE, 800u + (uint32_t)i, lx, ly, lantern_boost,
                   1, 1, 0, 1, 0.0);
    }

    static const int hedge_r[][3] = {
        { 7, 1, -2 }, { 8, 1, -2 }, { 9, 1, -2 }, { 8, 2, -2 },
        { 8, 1, -1 }, { 9, 1, -1 },
    };
    for (int i = 0; i < (int)(sizeof(hedge_r) / sizeof(hedge_r[0])); i++) {
        draw_block(fb, hedge_r[i][0], hedge_r[i][1] - 0.1, hedge_r[i][2],
                   1.0, 1.0, 1.0, BLK_HEDGE, 900u + (uint32_t)i, lx, ly, lantern_boost,
                   1, 1, 1, 0, 0.0);
    }

    for (int gz = -1; gz <= 7; gz++) {
        for (int gx = -14; gx <= 13; gx++) {

            int in_pond = (gx >= 0 && gx <= 6 && gz >= 0 && gz <= 4);
            if (in_pond) continue;

            int is_rim = (gx >= -1 && gx <= 7 && gz >= -1 && gz <= 5);
            BlockType btype = BLK_GRASS;
            double bh = 1.0;
            double by = -0.5;

            if (is_rim && (gx == -1 || gx == 7 || gz == -1 || gz == 5)) {
                btype = ((gx + gz) % 2 == 0) ? BLK_MOSS_STONE : BLK_STONE;
                if (gz == 5 && gx >= 2 && gx <= 4) btype = BLK_MOSS_STONE;
            } else if (gx >= -5 && gx <= -2 && gz >= 1 && gz <= 2) {

                btype = BLK_MOSS;
                by = -0.49;
            } else if (gz == 3 && gx >= -5 && gx <= -2 && (gx % 2 == 0)) {

                btype = BLK_MOSS_STONE;
                by = -0.49;
            }

            int show_front = (gz == 7) || (gz == -1 && gx >= 0 && gx <= 6);
            if (gz == 5 || gz == 6 || gz == 7) show_front = 1;
            int show_left = (gx == 7 && gz >= 0 && gz <= 4);
            int show_right = (gx == -1 && gz >= 0 && gz <= 4);

            draw_block(fb, (double)gx, by, (double)gz, 1.0, bh, 1.0,
                       btype, (uint32_t)(gx * 31 + gz * 97 + 1000),
                       lx, ly, lantern_boost,
                       1, show_front, show_left, show_right, 0.0);
        }
    }

    // pond edge made me lose my mind
    int py0 = 242, py1 = 302;
    float pond_z = 26.0f;

    for (int y = py0; y <= py1; y++) {
        double bz = (double)(y - ISO_OY) / TILE_H;
        Pt2 wl = proj_world(0.0, -0.5, bz);
        Pt2 wr = proj_world(7.0, -0.5, bz);
        double lx_edge = wl.x;
        double rx_edge = wr.x;
        int ix0 = (int)floor(lx_edge);
        int ix1 = (int)ceil(rx_edge);
        if (ix0 < 0) ix0 = 0;
        if (ix1 >= fb->w) ix1 = fb->w - 1;
        for (int x = ix0; x <= ix1; x++) {
            if (x < lx_edge || x > rx_edge) continue;

            double dcx = (x - 400.0) / 104.0;
            double dcy = (y - 272.0) / 34.0;

            double edge_d = sqrt(dcx * dcx * 0.85 + dcy * dcy * 1.15);
            RGB deep = rgb_make(22, 58, 82);
            RGB mid  = rgb_make(34, 90, 114);
            RGB shal = rgb_make(58, 128, 140);
            RGB wc = (edge_d < 0.55) ? rgb_mix(deep, mid, edge_d / 0.55)
                                     : rgb_mix(mid, shal, clampd((edge_d - 0.55) / 0.45, 0.0, 1.0));

            double wave = sin((x * 0.11 + t * 1.4)) * cos((y * 0.22 - t * 0.9));
            int wx = (int)((x + t * 4.0) / 4.0);
            int wy = (int)(y / 3.0);
            double pix_sh = hash2f(wx, wy, 777u);
            if (wave > 0.52 && pix_sh > 0.55) {
                wc = rgb_mix(wc, rgb_make(122, 188, 198), 0.26);
            }

            double lrx = 468.0 + sin(t * 2.1 + y * 0.35) * 4.5;
            double lrd = fabs(x - lrx);
            if (lrd < 24.0 && y < 292) {
                double rf = (1.0 - lrd / 24.0) * (0.36 + 0.12 * sin(t * 5.0 + y * 0.5));
                wc = rgb_mix(wc, rgb_make(255, 208, 118), rf * lantern_boost);
            }

            double mrx = 342.0 + sin(t * 1.2 + y * 0.4) * 3.0;
            double mrd = fabs(x - mrx);
            if (mrd < 12.0 && pix_sh > 0.78) {
                wc = rgb_mix(wc, rgb_make(210, 232, 236), (1.0 - mrd / 12.0) * 0.32);
            }

            for (int ri = 0; ri < MAX_RIPPLES; ri++) {
                const Ripple *rp = &app->ripples[ri];
                double age = app->time - rp->start_t;
                if (age < 0.0 || age > rp->dur || rp->max_r <= 1.0) continue;
                double prog = age / rp->dur;
                double cur_r = lerpd(6.0, rp->max_r, prog);
                double dist = sqrt((x - rp->x) * (x - rp->x) + ((y - rp->z) * 2.2) * ((y - rp->z) * 2.2));
                if (fabs(dist - cur_r) < 1.35) {
                    double ra = (1.0 - prog) * 0.38;
                    wc = rgb_mix(wc, rgb_make(198, 232, 236), ra);
                }
            }

            if (y < py0 + 6) wc = rgb_scale(wc, lerpd(0.64, 1.0, (double)(y - py0) / 6.0));
            if (x < lx_edge + 5) wc = rgb_scale(wc, lerpd(0.74, 1.0, (x - lx_edge) / 5.0));
            if (x > rx_edge - 5) wc = rgb_scale(wc, lerpd(0.74, 1.0, (rx_edge - x) / 5.0));

            fb_put_px(fb, x, y, pond_z, wc);
        }
    }

    draw_lotus_world(fb, app, bt, 400.0, 270.0, 0.78, pond_z + 1.0, 1);

    draw_lily_pad(fb, 344.0, 278.0 + sin(t * 1.1) * 0.6, 17.0, 7.2, 0.5,
                  pond_z + 2.5, clampd((bt - 0.15) / 1.1, 0.0, 1.0), lx, ly, lantern_boost);
    draw_lily_pad(fb, 456.0, 256.0 + sin(t * 1.3 + 1.2) * 0.6, 15.0, 6.4, -2.4,
                  pond_z + 2.0, clampd((bt - 0.30) / 1.1, 0.0, 1.0), lx, ly, lantern_boost);
    draw_lily_pad(fb, 448.0, 287.0 + sin(t * 1.0 + 2.1) * 0.5, 13.0, 5.4, 2.2,
                  pond_z + 3.0, clampd((bt - 0.45) / 1.1, 0.0, 1.0), lx, ly, lantern_boost);

    draw_lotus_world(fb, app, bt, 400.0, 266.0, 0.80, pond_z + 14.0, 0);

    fb_draw_ellipse_z(fb, 524.0, 256.0, 44.0, 18.0, 6.0, 0.0, rgb_make(12, 26, 20), 0.34);

    draw_block(fb, 8.65, 0.5, 0.2, 0.36, 4.35, 0.36, BLK_WOOD, 511u, lx, ly, lantern_boost,
               1, 1, 1, 1, 30.0);

    draw_block(fb, 7.15, 4.55, 0.24, 1.85, 0.28, 0.28, BLK_WOOD, 519u, lx, ly, lantern_boost,
               1, 1, 1, 1, 30.0);

    draw_block(fb, 8.32, 4.18, 0.26, 0.35, 0.35, 0.24, BLK_WOOD, 525u, lx, ly, lantern_boost,
               1, 1, 1, 0, 30.0);

    int chain_x = (int)lx;
    for (int cy = 171; cy < (int)ly - 8; cy += 2) {
        fb_put_px(fb, chain_x, cy, 48.0f, rgb_make(76, 84, 92));
        fb_put_px(fb, chain_x + 1, cy + 1, 48.0f, rgb_make(50, 56, 62));
    }

    int lxi = (int)lx - 5;
    int lyi = (int)ly - 7;

    fb_fill_rect_blend(fb, lxi + 1, lyi - 2, 9, 2, rgb_make(46, 52, 58), 1.0);
    fb_fill_rect_blend(fb, lxi, lyi, 11, 1, rgb_make(68, 76, 84), 1.0);
    fb_fill_rect_blend(fb, lxi, lyi + 12, 11, 2, rgb_make(42, 48, 54), 1.0);

    RGB core_outer = rgb_make(248, 174, 62);
    RGB core_mid   = rgb_make(255, 224, 128);
    RGB core_hot   = rgb_make(255, 248, 210);
    fb_fill_rect_blend(fb, lxi + 1, lyi + 1, 9, 11, core_outer, 1.0);
    fb_fill_rect_blend(fb, lxi + 2, lyi + 2, 7, 9, core_mid, 1.0);
    fb_fill_rect_blend(fb, lxi + 3, lyi + 4, 5, 5, core_hot, 1.0);

    fb_fill_rect_blend(fb, lxi, lyi + 1, 1, 11, rgb_make(44, 50, 56), 1.0);
    fb_fill_rect_blend(fb, lxi + 10, lyi + 1, 1, 11, rgb_make(44, 50, 56), 1.0);

    fb_add_glow_circle(fb, lx, ly, 42.0, rgb_make(255, 212, 120), 0.24 * flicker * lantern_boost);
    fb_add_glow_circle(fb, lx, ly, 16.0, rgb_make(255, 244, 198), 0.30 * flicker * lantern_boost);

    draw_pixel_tuft(fb, 128, 260, 52.0f, 1, rgb_make(250, 212, 222));
    draw_pixel_tuft(fb, 152, 286, 62.0f, 1, rgb_make(255, 250, 242));
    draw_pixel_tuft(fb, 184, 294, 65.0f, 0, rgb_make(255, 255, 255));
    draw_pixel_tuft(fb, 280, 296, 65.0f, 1, rgb_make(252, 218, 228));
    draw_pixel_tuft(fb, 534, 282, 58.0f, 1, rgb_make(255, 248, 236));
    draw_pixel_tuft(fb, 558, 262, 50.0f, 0, rgb_make(255, 255, 255));
    draw_pixel_tuft(fb, 108, 280, 55.0f, 0, rgb_make(255, 255, 255));

    fb_fill_rect_blend(fb, 122, 204, 3, 3, rgb_make(250, 210, 224), 0.90);
    fb_fill_rect_blend(fb, 156, 218, 2, 2, rgb_make(255, 248, 242), 0.85);
    fb_fill_rect_blend(fb, 532, 206, 3, 3, rgb_make(252, 208, 220), 0.90);
    fb_fill_rect_blend(fb, 558, 224, 2, 2, rgb_make(255, 246, 232), 0.82);

    double sh_grow = clampd(bt / 1.1, 0.0, 1.0);
    if (sh_grow > 0.02) {
        fb_draw_ellipse_z(fb, 236.0, 272.0, 52.0, 44.0 * sh_grow, 12.0 * sh_grow, 0.0,
                          rgb_make(14, 34, 22), 0.34 * sh_grow);
    }

    draw_lily_world(fb, app, bt, 236.0, 276.0, 0.148, 120.0);

    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &app->particles[i];
        if (p->max_life <= 0.0) continue;
        if (p->kind != 0 && p->kind != 2 && p->life >= p->max_life) continue;

        double a = 1.0;
        if (p->kind == 0) {
            a = 0.25 + 0.75 * pow(sin(t * 2.1 + p->phase), 2.0);
            a *= (0.72 + 0.28 * app->joy_boost);
            fb_add_glow_circle(fb, p->x, p->y, 6.5 + 3.0 * app->joy_boost, p->color, 0.24 * a);
            fb_fill_rect_blend(fb, (int)p->x, (int)p->y, 2, 2, rgb_make(255, 250, 224), a);
        } else if (p->kind == 2) {

            double tilt = sin(t * 2.5 + p->phase);
            fb_blend_px(fb, (int)p->x, (int)p->y, p->color, 0.80);
            fb_blend_px(fb, (int)p->x + (tilt > 0 ? 1 : -1), (int)p->y, p->color, 0.60);
            fb_blend_px(fb, (int)p->x, (int)p->y + 1, rgb_scale(p->color, 0.88), 0.55);
        } else {
            double life_u = p->life / p->max_life;
            a = sin(life_u * PI);
            if (p->kind == 3) {
                fb_add_glow_circle(fb, p->x, p->y, 5.5, p->color, 0.28 * a);
            }
            fb_fill_rect_blend(fb, (int)p->x, (int)p->y,
                               p->size > 1.5 ? 2 : 1, p->size > 1.5 ? 2 : 1, p->color, a * 0.92);
        }
    }

    if (app->ascii_mode) {
        fb_post_ascii(fb, t);
    } else {
        fb_post_bloom(fb, 0.16 + 0.14 * app->joy_boost);
    }

    for (int y = 0; y < fb->h; y++) {
        double dy = (y + 0.5 - fb->h * 0.5) / (fb->h * 0.5);
        for (int x = 0; x < fb->w; x++) {
            double dx = (x + 0.5 - fb->w * 0.5) / (fb->w * 0.5);
            double r2 = dx * dx * 0.65 + dy * dy * 0.72;
            if (r2 > 0.55) {
                double vig = clampd((r2 - 0.55) * 0.38, 0.0, 0.28);
                fb_blend_px(fb, x, y, rgb_make(6, 12, 16), vig);
            }
        }
    }

    if (app->gate_fade > 0.01) {
        fb_fill_rect_blend(fb, 0, 0, fb->w, fb->h, rgb_make(8, 16, 22), 0.66 * app->gate_fade);
    }
}

