#include "bouquet.h"
#include <math.h>
#include <stdlib.h>

static Vec3 get_key_light(void) {
    return v3_norm(vec3(-0.46, -0.66, 0.60));
}

static Vec3 get_lantern_light(void) {
    return v3_norm(vec3(0.78, -0.25, 0.56));
}

static const LilyPalette PAL_WHITE_LILY = {
    { 132, 162,  90 },
    { 222, 224, 218 },
    { 250, 248, 242 },
    { 208, 118,  34 },
    { 134,  88,  60 },
    1, 0, 1
};

static const LilyPalette PAL_BLUSH_LILY = {
    { 146, 162, 102 },
    { 230, 212, 214 },
    { 248, 242, 242 },
    { 214, 128,  40 },
    { 144,  86,  76 },
    1, 0, 0
};

static const LilyPalette PAL_BUD_GREEN = {
    {  40,  96,  42 },
    {  88, 156,  76 },
    { 212, 232, 198 },
    { 220, 164,  54 },
    {  84, 114,  66 },
    0, 0, 0
};

static const LilyPalette PAL_LOTUS_OUTER = {
    { 196, 102, 134 },
    { 234, 178, 198 },
    { 250, 236, 242 },
    { 238, 188,  60 },
    { 176,  86, 118 },
    0, 0, 0
};

static const LilyPalette PAL_LOTUS_MID = {
    { 186,  76, 114 },
    { 230, 138, 170 },
    { 250, 224, 234 },
    { 244, 196,  66 },
    { 168,  68, 104 },
    0, 0, 0
};

static const LilyPalette PAL_LOTUS_INNER = {
    { 228, 176,  98 },
    { 238, 152, 182 },
    { 252, 236, 242 },
    { 248, 204,  76 },
    { 186,  86, 120 },
    0, 0, 0
};

static const double BANDS[BAND_COUNT] = { -1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0 };

double wind_amount(double t) {
    return smoothstep01((t - 2.9) / 1.8);
}

double sway_x(double y, double t) {
    double w = wind_amount(t);
    double h = clampd(-y / 1000.0, 0.0, 1.25);
    if (w <= 0.0 || h <= 0.0) return 0.0;
    double ph = -y * 0.0018;
    double gust = sin(t * 1.15 - ph) * 0.58
                + sin(t * 2.05 - ph * 1.5 + 1.3) * 0.20
                + sin(t * 0.52 + 0.7) * 0.32;
    return w * 14.0 * pow(h, 1.45) * gust;
}

double flutter_offset(uint32_t seed, double t) {
    return wind_amount(t) * 2.2 * sin(t * 2.3 + (double)seed);
}

void stem_point(const Stem *st, double u, double *ox, double *oy) {
    double a = 1.0 - u;
    *ox = a * a * st->bx + 2.0 * a * u * st->cx + u * u * st->x;
    *oy = a * a * st->by + 2.0 * a * u * st->cy + u * u * st->y;
}

double stem_angle(const Stem *st, double u) {
    double dx = 2.0 * (1.0 - u) * (st->cx - st->bx) + 2.0 * u * (st->x - st->cx);
    double dy = 2.0 * (1.0 - u) * (st->cy - st->by) + 2.0 * u * (st->y - st->cy);
    return atan2(dy, dx);
}

void flowers_init(AppState *app) {
    Rng rng;
    rng_seed(&rng, 54440u);

    typedef struct {
        double x, y, z, size;
        const LilyPalette *pal;
        Vec3 axis;
        double spin;
        double bloom_start, bloom_dur;
        double stem_start, stem_dur;
        double thick;
        int is_stay_bud;
        double bud_shape;
    } LilySpec;

    static const LilySpec specs[4] = {

        { -10.0, -760.0,  22.0, 290.0, &PAL_WHITE_LILY, {  0.14, -0.14, 0.98 }, 0.52 * TAU,
          1.75, 2.25,  0.00, 1.35, 1.32,  0, 0.0 },

        {-245.0, -545.0,  -6.0, 206.0, &PAL_BLUSH_LILY, { -0.46, -0.18, 0.87 }, 0.24 * TAU,
          2.25, 2.15,  0.18, 1.25, 1.00,  0, 0.0 },

        { 225.0, -640.0, -14.0, 124.0, &PAL_WHITE_LILY, {  0.48, -0.52, 0.71 }, 0.14 * TAU,
          2.95, 2.30,  0.28, 1.30, 0.86,  0, 0.48 },

        {-165.0, -915.0, -22.0,  96.0, &PAL_BUD_GREEN,  { -0.26, -0.82, 0.51 }, 0.65 * TAU,
          9.99, 1.00,  0.34, 1.25, 0.72,  1, 1.0 }
    };

    app->lily_count = 4;
    for (int i = 0; i < 4; i++) {
        Lily *l = &app->lilies[i];
        const LilySpec *sp = &specs[i];
        l->x = sp->x;
        l->y = sp->y;
        l->z = sp->z;
        l->size = sp->size;
        l->pal = sp->pal;
        l->axis = v3_norm(sp->axis);
        l->spin = sp->spin;
        l->stem.bx = clampd(sp->x * 0.20, -48.0, 48.0) + (rng_next(&rng) - 0.5) * 16.0;
        l->stem.by = 0.0;
        l->stem.x = sp->x;
        l->stem.y = sp->y;
        double bow = (i == 0 ? 48.0 : (i == 1 ? -46.0 : (i == 2 ? 52.0 : -34.0)));
        l->stem.cx = lerpd(l->stem.bx, sp->x, 0.46) + bow;
        l->stem.cy = sp->y * 0.46;
        l->stem.start = sp->stem_start;
        l->stem.dur = sp->stem_dur;
        l->stem.thick = sp->thick;
        l->stem.leaf_count = (i < 2) ? 2 : 1;
        for (int k = 0; k < l->stem.leaf_count; k++) {
            StemLeaf *lf = &l->stem.leaves[k];
            lf->u = (k == 0) ? 0.34 + 0.08 * i : 0.60 + 0.04 * i;
            if (lf->u > 0.74) lf->u = 0.72;
            lf->side = ((k + i) % 2 == 0) ? -1 : 1;
            lf->len = 165.0 + rng_next(&rng) * 70.0;
            lf->width = 18.0 + rng_next(&rng) * 6.0;
            lf->spread = 0.52 + rng_next(&rng) * 0.35;
            lf->droop = 0.28 + rng_next(&rng) * 0.14;
        }
        l->bud_start = l->stem.start + l->stem.dur - 0.28;
        l->bloom_start = sp->bloom_start;
        l->bloom_dur = sp->bloom_dur;
        l->seed = 1000u + (uint32_t)(i * 97);
        l->is_stay_bud = sp->is_stay_bud;
        l->bud_shape = sp->bud_shape;
        l->sway_scale = 1.0;
    }

    static const double leaf_defs[8][6] = {
        { -22.0,  -30.0, PI - 0.14, 340.0, 28.0, 0.18 },
        { -42.0, -105.0, PI + 0.18, 280.0, 25.0, 0.15 },
        { -52.0, -175.0, PI + 0.52, 235.0, 22.0, 0.10 },
        { -10.0,   12.0, PI - 0.38, 235.0, 23.0, 0.20 },
        {  28.0,  -40.0,  0.14,     310.0, 27.0, 0.19 },
        {  46.0, -118.0, -0.18,     260.0, 24.0, 0.16 },
        {  50.0, -190.0, -0.50,     215.0, 21.0, 0.10 },
        {  18.0,    8.0,  0.34,     210.0, 22.0, 0.22 },
    };

    app->base_leaf_count = 8;
    for (int i = 0; i < 8; i++) {
        BaseLeaf *lf = &app->base_leaves[i];
        lf->x = leaf_defs[i][0];
        lf->y = leaf_defs[i][1];
        lf->ang = leaf_defs[i][2];
        lf->len = leaf_defs[i][3];
        lf->w = leaf_defs[i][4];
        double droop = leaf_defs[i][5];
        lf->bend = (cos(lf->ang) > 0.0 ? 1.0 : -1.0) * lf->len * droop;
        lf->start = 0.22 + i * 0.08 + rng_next(&rng) * 0.08;
        lf->dur = 0.85;
    }

    app->lotus.x = 0.0;
    app->lotus.y = 0.0;
    app->lotus.z = 0.0;
    app->lotus.radius = 52.0;
    app->lotus.bloom_start = 1.95;
    app->lotus.bloom_dur = 2.40;
    app->lotus.seed = 7771u;
}

// petal math stolen from bouquet.html
static void build_petal(Petal3 *pt, Vec3 A, Vec3 U, Vec3 V, double phi,
                        double L, double hw_max, double thB, double thT,
                        double cup, double twist, double fold) {
    Vec3 Rd = v3_add(v3_mul(U, cos(phi)), v3_mul(V, sin(phi)));
    Vec3 T  = v3_add(v3_mul(U, -sin(phi)), v3_mul(V, cos(phi)));
    Vec3 p = vec3(0.0, 0.0, 0.0);
    double z_sum = 0.0;

    for (int i = 0; i <= PETAL_N; i++) {
        double u = (double)i / (double)PETAL_N;
        double th = lerpd(thB, thT, pow(u, 1.45));
        Vec3 d = v3_add(v3_mul(A, cos(th)), v3_mul(Rd, sin(th)));
        Vec3 n = v3_add(v3_mul(A, sin(th)), v3_mul(Rd, -cos(th)));

        double m = 0.38;
        double shape = (u < m)
            ? pow(sin((PI * 0.5) * (u / m)), 0.80)
            : pow((1.0 - u) / (1.0 - m), 0.80);
        double hw = hw_max * (shape + 0.14 * (1.0 - u));

        pt->ctr[i] = v3_add(p, v3_mul(T, twist * L * u * u * u));
        pt->hws[i] = hw;
        pt->nrm[i] = n;
        z_sum += pt->ctr[i].z;

        p = v3_add(p, v3_mul(d, L / (double)PETAL_N));
    }

    pt->T = T;
    pt->cup = cup;
    pt->fold = fold;
    pt->avg_z = z_sum / (double)(PETAL_N + 1);
    pt->n_mid = pt->nrm[(int)(PETAL_N * 0.45 + 0.5)];
}

static Vec3 petal_at(const Petal3 *pt, int i, double v) {
    double disp = (pt->cup * v * v + pt->fold * fabs(v)) * pt->hws[i];
    return v3_add(v3_add(pt->ctr[i], v3_mul(pt->T, pt->hws[i] * v)),
                  v3_mul(pt->nrm[i], disp));
}

static RGB petal_base_color(const LilyPalette *pal, double u, double bud_mix) {
    RGB bud_green = rgb_make(62, 134, 58);
    RGB c0 = rgb_mix(pal->throat, bud_green, bud_mix);
    RGB c1 = rgb_mix(pal->body, pal->throat, bud_mix);
    double stop1 = lerpd(0.32, 0.25, bud_mix);
    if (u < stop1) {
        return rgb_mix(c0, c1, u / stop1);
    } else if (u < 0.76) {
        return rgb_mix(c1, pal->body, (u - stop1) / (0.76 - stop1));
    } else {
        return rgb_mix(pal->body, pal->tip, (u - 0.76) / 0.24);
    }
}

static void draw_petal3(Framebuffer *fb, double fx, double fy, double z_base,
                        const Petal3 *pt, const LilyPalette *pal,
                        uint32_t seed, double bud_mix, double lantern_glow,
                        int is_reflection, double alpha_scale) {
    Vec3 L_key = get_key_light();
    Vec3 L_rim = get_lantern_light();
    RGB rim_col = rgb_make(255, 206, 128);
    RGB ambient_cool = rgb_make(122, 146, 152);
    RGB crease_col = rgb_mix(pal->throat, rgb_make(46, 62, 52), 0.36);

    double frontness = smoothstep01((pt->n_mid.z + 0.22) / 0.44);
    double open_detail = 1.0 - bud_mix;
    double ry_sign = is_reflection ? -0.46 : 1.0;

    for (int j = 0; j < BAND_COUNT - 1; j++) {
        double v0 = BANDS[j];
        double v1 = BANDS[j + 1];
        double vm = (v0 + v1) * 0.5;
        double sign_vm = vm >= 0.0 ? 1.0 : -1.0;

        Vec3 nb = v3_norm(v3_add(pt->n_mid, v3_mul(pt->T, -(2.0 * pt->cup * vm + pt->fold * sign_vm))));
        double ndl_f = clampd(v3_dot(nb, L_key), 0.0, 1.0);
        double ndl_b = clampd(-v3_dot(nb, L_key), 0.0, 1.0);
        double lit_front = 0.46 + 0.62 * ndl_f;
        double lit_back  = (0.42 + 0.52 * ndl_b) * 0.82;
        double lam = lerpd(lit_back, lit_front, frontness) * pt->tone;

        double edge_ao = fabs(vm) * 0.10;
        double rim_dot = clampd(v3_dot(nb, L_rim), 0.0, 1.0);
        double rim_amt = rim_dot * rim_dot * lantern_glow * 0.18;

        double edge_glow = (fabs(vm) > 0.68 ? 0.03 : 0.0) * open_detail;

        for (int i = 0; i < PETAL_N; i++) {
            double u0 = (double)i / (double)PETAL_N;
            double u1 = (double)(i + 1) / (double)PETAL_N;

            RGB bc0 = petal_base_color(pal, u0, bud_mix);
            RGB bc1 = petal_base_color(pal, u1, bud_mix);
            double shade_k = clampd(lam - edge_ao + edge_glow, 0.36, 1.12);
            RGB c_a = bc0;
            RGB c_b = bc1;
            if (shade_k < 1.0) {
                double sh = (1.0 - shade_k) * 0.82;
                c_a = rgb_mix(c_a, rgb_mix(rgb_scale(c_a, 0.42), ambient_cool, 0.32), sh);
                c_b = rgb_mix(c_b, rgb_mix(rgb_scale(c_b, 0.42), ambient_cool, 0.32), sh);
            } else {
                RGB hi = rgb_make(254, 250, 242);
                c_a = rgb_mix(c_a, hi, clampd((shade_k - 1.0) * 0.45, 0.0, 0.18));
                c_b = rgb_mix(c_b, hi, clampd((shade_k - 1.0) * 0.45, 0.0, 0.18));
            }
            if (rim_amt > 0.005) {
                c_a = rgb_mix(c_a, rim_col, rim_amt);
                c_b = rgb_mix(c_b, rim_col, rim_amt);
            }
            if (fabs(vm) < 0.22) {
                double rib_mix = (0.19 + 0.19 * open_detail) * (1.0 - u0 * 0.42) * lerpd(0.45, 1.0, frontness);
                c_a = rgb_mix(c_a, crease_col, rib_mix);
                c_b = rgb_mix(c_b, crease_col, rib_mix * 0.92);
            }
            if (is_reflection) {
                RGB water_tint = rgb_make(32, 74, 92);
                c_a = rgb_mix(c_a, water_tint, 0.58);
                c_b = rgb_mix(c_b, water_tint, 0.58);
            }

            Vec3 p0 = petal_at(pt, i, v0);
            Vec3 p1 = petal_at(pt, i, v1);
            Vec3 p2 = petal_at(pt, i + 1, v1);
            Vec3 p3 = petal_at(pt, i + 1, v0);

            double zz0 = z_base + (is_reflection ? -p0.z * 0.1 - 12.0 : p0.z);
            double zz1 = z_base + (is_reflection ? -p1.z * 0.1 - 12.0 : p1.z);
            double zz2 = z_base + (is_reflection ? -p2.z * 0.1 - 12.0 : p2.z);
            double zz3 = z_base + (is_reflection ? -p3.z * 0.1 - 12.0 : p3.z);

            fb_fill_quad_z(fb,
                           fx + p0.x, fy + p0.y * ry_sign, zz0, c_a,
                           fx + p1.x, fy + p1.y * ry_sign, zz1, c_a,
                           fx + p2.x, fy + p2.y * ry_sign, zz2, c_b,
                           fx + p3.x, fy + p3.y * ry_sign, zz3, c_b,
                           alpha_scale);
        }
    }

    if (is_reflection) return;

    double rib_a = lerpd(0.38, 0.76, frontness) * (0.42 + 0.58 * open_detail) * alpha_scale;
    for (int i = 0; i < (int)(PETAL_N * 0.88); i++) {
        Vec3 a = v3_add(pt->ctr[i], v3_mul(pt->nrm[i], 0.4));
        Vec3 b = v3_add(pt->ctr[i + 1], v3_mul(pt->nrm[i + 1], 0.4));
        fb_draw_line_z(fb,
                       fx + a.x, fy + a.y, z_base + a.z + 0.6,
                       fx + b.x, fy + b.y, z_base + b.z + 0.6,
                       1.05, crease_col, rib_a * 0.62);
    }

    if (open_detail > 0.15) {
        static const double vein_vs[4] = { -0.56, -0.26, 0.26, 0.56 };
        RGB vein_col = rgb_mix(pal->throat, pal->body, 0.55);
        for (int vi = 0; vi < 4; vi++) {
            for (int i = 1; i < PETAL_N - 2; i++) {
                double taper0 = 1.0 - ((double)i / PETAL_N) * 0.58;
                double taper1 = 1.0 - ((double)(i + 1) / PETAL_N) * 0.58;
                Vec3 a = petal_at(pt, i, vein_vs[vi] * taper0);
                Vec3 b = petal_at(pt, i + 1, vein_vs[vi] * taper1);
                fb_draw_line_z(fb,
                               fx + a.x, fy + a.y, z_base + a.z + 0.45,
                               fx + b.x, fy + b.y, z_base + b.z + 0.45,
                               0.75, vein_col, 0.16 * open_detail * alpha_scale);
            }
        }
    }

    double mark_a = frontness * open_detail * alpha_scale;
    if (pal->has_freckles && mark_a > 0.08) {
        Rng r;
        rng_seed(&r, seed);
        for (int k = 0; k < 10; k++) {
            int idx = 1 + (int)(rng_next(&r) * (PETAL_N * 0.36));
            double v = (rng_next(&r) - 0.5) * 1.25;
            Vec3 fp = petal_at(pt, idx, v);
            double rad = 0.65 + rng_next(&r) * 0.6;
            fb_draw_ellipse_z(fb, fx + fp.x, fy + fp.y, z_base + fp.z + 1.0,
                              rad, rad, 0.0, pal->freckle, 0.58 * mark_a);
        }
    }
}

static int cmp_petal_key(const void *pa, const void *pb) {
    const Petal3 *a = (const Petal3 *)pa;
    const Petal3 *b = (const Petal3 *)pb;
    if (a->key < b->key) return -1;
    if (a->key > b->key) return 1;
    return 0;
}

static void draw_lily3(Framebuffer *fb, double fx, double fy, double z_base,
                       Vec3 A, double spin, double L, double open,
                       const LilyPalette *pal, uint32_t seed,
                       double bud_shape, Vec3 Aref, double lantern_glow) {
    if (L < 2.5) return;

    Vec3 Ur, Vr;
    frame3(Aref, spin, &Ur, &Vr);
    Vec3 U = rot_to(Ur, Aref, A);
    Vec3 V = rot_to(Vr, Aref, A);

    double bud_mix = 1.0 - smoothstep01((open - 0.05) / 0.42);
    Petal3 petals[6];

    for (int k = 0; k < 6; k++) {
        int inner = (k % 2 == 1);
        double phi = (double)k * (PI / 3.0);
        double thB = lerpd(lerpd(0.76, 0.48, bud_shape), inner ? 0.98 : 1.05, open);
        double thT = lerpd(lerpd(-0.48, -0.30, bud_shape), inner ? 2.42 : 2.58, pow(open, 1.15));
        double hw  = L * lerpd(lerpd(0.35, 0.28, bud_shape), inner ? 0.275 : 0.238, smoothstep01(open));
        double cup = lerpd(0.15, 0.10, open);
        double fold = lerpd(0.05, 0.44, open);
        double twist = (double)(((k * 53 + (int)seed) % 7) - 3) / 3.0 * 0.06 * open;

        build_petal(&petals[k], A, U, V, phi, (inner ? 0.97 : 1.0) * L * 1.03,
                    hw, thB, thT, cup, twist, fold);
        petals[k].k = k;
        Vec3 Rr = v3_add(v3_mul(Ur, cos(phi)), v3_mul(Vr, sin(phi)));
        petals[k].key = Rr.z + (inner ? 0.12 : 0.0);
        petals[k].tone = 0.87 + ((double)((k * 71 + (int)seed * 13) % 11) / 10.0) * 0.25;
        petals[k].ring = inner ? 1 : 0;
    }

    qsort(petals, 6, sizeof(Petal3), cmp_petal_key);

    double sv = smoothstep01((open - 0.42) / 0.50);

    int centre_done = 0;
    for (int i = 0; i < 6; i++) {
        if (!centre_done && petals[i].key > 0.48) {
            centre_done = 1;
            if (sv > 0.02) {

                double throat_a = sv * clampd(A.z + 0.3, 0.0, 1.0);
                fb_add_glow_circle(fb, fx, fy, L * 0.32, rgb_make(198, 224, 128), 0.26 * throat_a);

                for (int k = 0; k < 6; k++) {
                    double phi = (double)k * (PI / 3.0) + PI / 6.0 + 0.08;
                    Vec3 Rd = v3_add(v3_mul(U, cos(phi)), v3_mul(V, sin(phi)));
                    double side = (fabs(A.z) < 0.7 && !pal->long_stamens) ? 0.72 : 1.0;
                    double len = L * (0.58 + (double)((k * 37 + (int)seed) % 10) / 50.0) * sv * side;
                    Vec3 mid = v3_add(v3_mul(A, len * 0.56), v3_mul(Rd, len * 0.15));
                    Vec3 end = v3_add(v3_mul(A, len * 0.84), v3_mul(Rd, len * 0.54));

                    Vec3 prev = vec3(0, 0, 0);
                    for (int s = 1; s <= 6; s++) {
                        double u = (double)s / 6.0;
                        double iu = 1.0 - u;
                        Vec3 cur = v3_add(v3_mul(mid, 2.0 * iu * u), v3_mul(end, u * u));
                        fb_draw_line_z(fb,
                                       fx + prev.x, fy + prev.y, z_base + prev.z + 2.0,
                                       fx + cur.x, fy + cur.y, z_base + cur.z + 2.0,
                                       clampd(L * 0.022, 0.9, 1.8),
                                       rgb_make(226, 232, 178), 0.95);
                        prev = cur;
                    }
                    double ang = atan2(end.y, end.x) + PI * 0.5;
                    fb_draw_ellipse_z(fb, fx + end.x, fy + end.y, z_base + end.z + 3.0,
                                      clampd(L * 0.056, 1.6, 4.2),
                                      clampd(L * 0.024, 0.9, 2.0),
                                      ang, pal->anther, 0.98);

                    fb_draw_ellipse_z(fb, fx + end.x - 0.5, fy + end.y - 0.5, z_base + end.z + 3.4,
                                      clampd(L * 0.022, 0.7, 1.5),
                                      clampd(L * 0.014, 0.6, 1.1),
                                      ang, rgb_make(255, 224, 118), 0.75);
                }

                Vec3 pe = v3_add(v3_mul(A, L * 0.72 * sv), v3_mul(U, L * 0.07 * sv));
                fb_draw_line_z(fb, fx, fy, z_base + 2.2,
                               fx + pe.x, fy + pe.y, z_base + pe.z + 2.2,
                               clampd(L * 0.025, 1.0, 2.0),
                               rgb_make(198, 222, 146), 0.92);
                fb_draw_ellipse_z(fb, fx + pe.x, fy + pe.y, z_base + pe.z + 3.2,
                                  clampd(L * 0.042, 1.2, 3.0),
                                  clampd(L * 0.036, 1.1, 2.6),
                                  0.0, rgb_make(156, 206, 98), 0.96);
            }
        }
        draw_petal3(fb, fx, fy, z_base + petals[i].avg_z * 0.12,
                    &petals[i], pal, seed + (uint32_t)petals[i].k,
                    bud_mix, lantern_glow, 0, 1.0);
    }

    if (!centre_done && sv > 0.02) {
        double throat_a = sv * clampd(A.z + 0.3, 0.0, 1.0);
        fb_add_glow_circle(fb, fx, fy, L * 0.30, rgb_make(198, 224, 128), 0.24 * throat_a);
    }
}

static void draw_leaf_at(Framebuffer *fb, double x, double y, double z_base,
                         double ang, double L, double w, double bend) {
    if (L < 2.0 || w < 0.8) return;
    double ca = cos(ang), sa = sin(ang);

    const int segs = 12;
    for (int i = 0; i < segs; i++) {
        double u0 = (double)i / (double)segs;
        double u1 = (double)(i + 1) / (double)segs;

        double w0 = w * sin(pow(u0, 0.72) * PI) * (1.0 - 0.12 * u0);
        double w1 = w * sin(pow(u1, 0.72) * PI) * (1.0 - 0.12 * u1);

        double lx0 = u0 * L;
        double ly0 = bend * u0 * u0;
        double lx1 = u1 * L;
        double ly1 = bend * u1 * u1;

        RGB c_base = rgb_make(24, 68, 30);
        RGB c_mid  = rgb_make(46, 124, 48);
        RGB c_tip  = rgb_make(96, 168, 82);
        RGB c0 = (u0 < 0.45) ? rgb_mix(c_base, c_mid, u0 / 0.45) : rgb_mix(c_mid, c_tip, (u0 - 0.45) / 0.55);
        RGB c1 = (u1 < 0.45) ? rgb_mix(c_base, c_mid, u1 / 0.45) : rgb_mix(c_mid, c_tip, (u1 - 0.45) / 0.55);
        RGB c0_dark = rgb_scale(c0, 0.72);
        RGB c1_dark = rgb_scale(c1, 0.72);

        double p0x = x + (lx0 * ca - (ly0 - w0) * sa);
        double p0y = y + (lx0 * sa + (ly0 - w0) * ca);
        double p1x = x + (lx0 * ca - (ly0 + w0) * sa);
        double p1y = y + (lx0 * sa + (ly0 + w0) * ca);
        double p2x = x + (lx1 * ca - (ly1 + w1) * sa);
        double p2y = y + (lx1 * sa + (ly1 + w1) * ca);
        double p3x = x + (lx1 * ca - (ly1 - w1) * sa);
        double p3y = y + (lx1 * sa + (ly1 - w1) * ca);
        double mx0 = x + (lx0 * ca - ly0 * sa);
        double my0 = y + (lx0 * sa + ly0 * ca);
        double mx1 = x + (lx1 * ca - ly1 * sa);
        double my1 = y + (lx1 * sa + ly1 * ca);

        fb_fill_quad_z(fb, p0x, p0y, z_base, c0, mx0, my0, z_base + 0.5, rgb_scale(c0, 1.06),
                       mx1, my1, z_base + 0.5, rgb_scale(c1, 1.06), p3x, p3y, z_base, c1, 1.0);
        fb_fill_quad_z(fb, mx0, my0, z_base + 0.4, c0_dark, p1x, p1y, z_base - 0.2, c0_dark,
                       p2x, p2y, z_base - 0.2, c1_dark, mx1, my1, z_base + 0.4, c1_dark, 1.0);

        fb_draw_line_z(fb, mx0, my0, z_base + 0.9, mx1, my1, z_base + 0.9,
                       0.85, rgb_make(16, 48, 22), 0.78);
    }
}

static double draw_stem(Framebuffer *fb, const Stem *st, double ox, double oy,
                        double scale, double z_base, double t, double fl) {
    double p = ease_in_out_cubic((t - st->start) / st->dur);
    if (p <= 0.001) return 0.0;

    int steps = 28;
    double th = st->thick * scale * 10.5;
    if (th < 1.8) th = 1.8;

    double px0 = 0.0, py0 = 0.0;
    for (int k = 0; k <= steps; k++) {
        double u = ((double)k / (double)steps) * p;
        double wx, wy;
        stem_point(st, u, &wx, &wy);
        double sx = ox + (wx + sway_x(wy, t) + fl * u * u) * scale;
        double sy = oy + wy * scale;
        if (k > 0) {

            fb_draw_line_z(fb, px0, py0, z_base - 0.5, sx, sy, z_base - 0.5,
                           th * 1.25, rgb_make(18, 52, 22), 1.0);

            fb_draw_line_z(fb, px0, py0, z_base, sx, sy, z_base,
                           th * 0.88, rgb_make(48, 122, 46), 1.0);

            fb_draw_line_z(fb, px0 - th * 0.20, py0, z_base + 0.35,
                           sx - th * 0.20, sy, z_base + 0.35,
                           th * 0.28, rgb_make(118, 184, 82), 0.78);
        }
        px0 = sx;
        py0 = sy;
    }
    return p;
}

void draw_lily_world(Framebuffer *fb, const AppState *app, double t,
                     double ox, double oy, double scale, double z_base) {
    double lantern_glow = 0.78 + 0.22 * app->joy_boost;

    double stem_p[4] = { 0 };
    for (int i = app->lily_count - 1; i >= 0; i--) {
        const Lily *l = &app->lilies[i];
        double fl = flutter_offset(l->seed, t);
        stem_p[i] = draw_stem(fb, &l->stem, ox, oy, scale, z_base + l->z * 0.4 - 6.0, t, fl);
    }

    for (int i = 0; i < app->base_leaf_count; i++) {
        const BaseLeaf *lf = &app->base_leaves[i];
        double p = ease_out_cubic((t - lf->start) / lf->dur);
        if (p <= 0.01) continue;
        double rustle = wind_amount(t) * 0.022 * sin(t * 1.5 + lf->len);
        double sx = ox + (lf->x + sway_x(lf->y, t)) * scale;
        double sy = oy + lf->y * scale;
        draw_leaf_at(fb, sx, sy, z_base + (i % 2 ? 2.0 : -3.0),
                     lf->ang + rustle, lf->len * p * scale,
                     lf->w * (0.45 + 0.55 * p) * scale,
                     lf->bend * p * scale);
    }

    for (int i = app->lily_count - 1; i >= 0; i--) {
        const Lily *l = &app->lilies[i];
        double fl = flutter_offset(l->seed, t);
        for (int k = 0; k < l->stem.leaf_count; k++) {
            const StemLeaf *lf = &l->stem.leaves[k];
            if (stem_p[i] < lf->u) continue;
            double lp = ease_out_cubic((stem_p[i] - lf->u) / 0.28 + fmax(0.0, t - (l->stem.start + l->stem.dur)) * 1.8);
            double wx, wy;
            stem_point(&l->stem, lf->u, &wx, &wy);
            double sx = ox + (wx + sway_x(wy, t) + fl * lf->u * lf->u) * scale;
            double sy = oy + wy * scale;
            double a = stem_angle(&l->stem, lf->u) + lf->side * lf->spread
                     + wind_amount(t) * 0.025 * sin(t * 1.7 + lf->len);
            draw_leaf_at(fb, sx, sy, z_base + l->z * 0.35 - 4.0,
                         a, lf->len * lp * scale,
                         lf->width * (0.5 + 0.5 * lp) * scale,
                         lf->side * lf->len * lf->droop * lp * scale);
        }
    }

    for (int i = app->lily_count - 1; i >= 0; i--) {
        const Lily *l = &app->lilies[i];
        double bud_p = ease_out_cubic((t - l->bud_start) / 0.72);
        if (bud_p <= 0.01) continue;

        double sa = stem_angle(&l->stem, 1.0);
        Vec3 bud_ax = v3_norm(vec3(cos(sa), sin(sa), 0.25));
        double dx = sway_x(l->y, t) + flutter_offset(l->seed, t);
        double fx = ox + (l->x + dx) * scale;
        double fy = oy + l->y * scale;
        double fz = z_base + l->z + (i == 0 ? 18.0 : (i == 1 ? 8.0 : -2.0));

        if (l->is_stay_bud) {
            Vec3 A = v3_norm(vec3(bud_ax.x + dx * 0.004, bud_ax.y, bud_ax.z));
            draw_lily3(fb, fx, fy, fz, A, l->spin,
                       l->size * bud_p * scale, 0.04, l->pal,
                       l->seed, l->bud_shape, A, lantern_glow);
        } else {
            double b = clampd((t - l->bloom_start) / l->bloom_dur, 0.0, 1.0);
            double o = smoothstep01(b / 0.78);
            double L = l->size * lerpd(0.46 * bud_p, 1.0, ease_in_out_cubic(b)) * scale;
            Vec3 A0 = v3_norm(v3_mix(bud_ax, l->axis, smoothstep01((b - 0.08) / 0.82)));
            Vec3 A = v3_norm(vec3(A0.x + dx * 0.0038, A0.y, A0.z));
            draw_lily3(fb, fx, fy, fz, A, l->spin, L, o, l->pal,
                       l->seed, l->bud_shape, l->axis, lantern_glow);
        }
    }
}

// lotus took me way too long
void draw_lotus_world(Framebuffer *fb, const AppState *app, double t,
                      double cx, double cy, double scale, double z_base, int reflection) {
    const Lotus *lt = &app->lotus;
    double sprout = ease_out_cubic((t - 0.35) / 1.25);
    if (sprout <= 0.01) return;

    double b = clampd((t - lt->bloom_start) / lt->bloom_dur, 0.0, 1.0);
    double open = smoothstep01(b);
    double R = lt->radius * lerpd(0.32 * sprout, 1.0, ease_in_out_cubic(b)) * scale;

    double bob = sin(t * 1.45) * 1.05 * scale;
    double fx = cx + sin(t * 0.72) * 0.8 * scale;
    double fy = cy + (reflection ? -bob * 0.6 + 6.5 * scale : bob);

    Vec3 A = v3_norm(vec3(sin(t * 0.65) * 0.03, -0.76, 0.65));
    Vec3 U, V;
    frame3(A, 0.18, &U, &V);

    Petal3 petals[18];
    int count = 0;

    for (int ring = 0; ring < 3; ring++) {
        double ring_open = smoothstep01(clampd((open - ring * 0.12) / 0.80, 0.0, 1.0));
        double phase_off = (ring == 1) ? (PI / 6.0) : (ring == 2 ? (PI / 12.0) : 0.0);
        double L = R * (ring == 0 ? 1.02 : (ring == 1 ? 0.86 : 0.66));
        double hw = L * (ring == 0 ? 0.34 : (ring == 1 ? 0.32 : 0.28));

        double thB = lerpd(0.55, ring == 0 ? 1.34 : (ring == 1 ? 1.02 : 0.68), ring_open);
        double thT = lerpd(-0.22, ring == 0 ? 1.66 : (ring == 1 ? 1.18 : 0.76), ring_open);
        double cup = ring == 0 ? 0.16 : (ring == 1 ? 0.24 : 0.30);
        double fold = ring == 0 ? 0.18 : 0.26;

        for (int k = 0; k < 6; k++) {
            double phi = (double)k * (PI / 3.0) + phase_off;
            Petal3 *pt = &petals[count++];
            build_petal(pt, A, U, V, phi, L, hw, thB, thT, cup, 0.0, fold);
            pt->k = k;
            pt->ring = ring;
            Vec3 Rr = v3_add(v3_mul(U, cos(phi)), v3_mul(V, sin(phi)));

            pt->key = Rr.z * 1.0 + (ring == 2 ? 0.22 : (ring == 1 ? 0.10 : 0.0));
            pt->tone = 0.90 + ((double)((k * 53 + ring * 29) % 7) / 6.0) * 0.16;
        }
    }

    qsort(petals, (size_t)count, sizeof(Petal3), cmp_petal_key);

    double alpha = reflection ? 0.30 : 1.0;
    double lantern_glow = 0.82 + 0.18 * app->joy_boost;

    int pod_done = 0;
    for (int i = 0; i < count; i++) {
        if (!reflection && !pod_done && petals[i].key > 0.24) {
            pod_done = 1;
            if (open > 0.32) {
                double pa = smoothstep01((open - 0.32) / 0.55);

                fb_add_glow_circle(fb, fx, fy - 2.0 * scale, R * 0.38,
                                   rgb_make(255, 224, 134), 0.28 * pa);

                for (int s = 0; s < 14; s++) {
                    double ang = (double)s * (TAU / 14.0);
                    double sx = fx + cos(ang) * R * 0.22 * pa;
                    double sy = fy - 2.0 * scale + sin(ang) * R * 0.13 * pa;
                    fb_draw_line_z(fb, fx + cos(ang) * R * 0.10, fy - 1.0 * scale + sin(ang) * R * 0.06,
                                   z_base + 5.5, sx, sy - 2.2 * scale, z_base + 6.5,
                                   0.95 * scale, rgb_make(248, 206, 78), 0.95 * pa);
                }

                fb_draw_ellipse_z(fb, fx, fy - 2.0 * scale, z_base + 7.0,
                                  R * 0.17 * pa, R * 0.10 * pa, 0.0,
                                  rgb_make(224, 212, 92), 0.95 * pa);
                fb_draw_ellipse_z(fb, fx, fy - 2.3 * scale, z_base + 7.2,
                                  R * 0.11 * pa, R * 0.06 * pa, 0.0,
                                  rgb_make(168, 178, 66), 0.85 * pa);
            }
        }
        const LilyPalette *pal = (petals[i].ring == 0) ? &PAL_LOTUS_OUTER
                               : (petals[i].ring == 1) ? &PAL_LOTUS_MID
                                                       : &PAL_LOTUS_INNER;
        draw_petal3(fb, fx, fy, z_base + (reflection ? -18.0 : petals[i].avg_z * 0.18 + petals[i].ring * 1.4),
                    &petals[i], pal, lt->seed + (uint32_t)(i * 31),
                    (1.0 - open) * 0.35, lantern_glow, reflection, alpha);
    }
}

