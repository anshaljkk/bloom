#ifndef BOUQUET_H
#define BOUQUET_H

#include <stdint.h>
#include <stddef.h>

#define FB_W 640
#define FB_H 360

#define WIN_DEFAULT_W 1280
#define WIN_DEFAULT_H 720

#define TAU 6.28318530717958647692
#define PI  3.14159265358979323846

#define PETAL_N       16
#define BAND_COUNT    7
#define MAX_LEAVES    4
#define MAX_STARS     140
#define MAX_PARTICLES 120
#define MAX_RIPPLES   12

typedef struct {
    double x, y, z;
} Vec3;

typedef struct {
    uint8_t r, g, b;
} RGB;

typedef struct {
    double r, g, b;
} ColorF;

typedef struct {
    uint32_t state;
} Rng;

typedef struct {
    RGB throat;
    RGB body;
    RGB tip;
    RGB anther;
    RGB freckle;
    int has_freckles;
    int has_rays;
    int long_stamens;
} LilyPalette;

typedef struct {
    double u;
    int side;
    double len;
    double width;
    double spread;
    double droop;
} StemLeaf;

typedef struct {
    double bx, by;
    double cx, cy;
    double x, y;
    double start, dur;
    double thick;
    int leaf_count;
    StemLeaf leaves[MAX_LEAVES];
} Stem;

typedef struct {
    double x, y, z;
    double size;
    const LilyPalette *pal;
    Stem stem;
    Vec3 axis;
    double spin;
    double bud_start;
    double bloom_start;
    double bloom_dur;
    uint32_t seed;
    int is_stay_bud;
    double bud_shape;
    double sway_scale;
} Lily;

typedef struct {
    double x, y;
    double ang;
    double len;
    double w;
    double bend;
    double start, dur;
} BaseLeaf;

typedef struct {
    Vec3 ctr[PETAL_N + 1];
    double hws[PETAL_N + 1];
    Vec3 nrm[PETAL_N + 1];
    Vec3 T;
    double cup;
    double fold;
    double avg_z;
    Vec3 n_mid;
    double key;
    double tone;
    int k;
    int ring;
} Petal3;

typedef struct {
    double x, y, z;
    double radius;
    double bloom_start;
    double bloom_dur;
    uint32_t seed;
} Lotus;

typedef struct {
    float x, y;
    float phase;
    float speed;
    float alpha;
    int big;
} Star;

typedef struct {
    double x, y, z;
    double vx, vy, vz;
    double life, max_life;
    double phase;
    double size;
    int kind;
    RGB color;
} Particle;

typedef struct {
    double x, z;
    double start_t;
    double dur;
    double max_r;
} Ripple;

typedef enum {
    SCENE_GATE = 0,
    SCENE_BLOOM,
    SCENE_PROPOSAL,
    SCENE_YES,
    SCENE_MAYBE
} SceneState;

typedef struct {
    int x, y, w, h;
} Rect;

typedef struct {
    int w, h;
    uint32_t *pixels;
    float *zbuf;
    uint32_t *glow_buf;
} Framebuffer;

typedef struct {
    SceneState state;
    double time;
    double bloom_t;
    double proposal_fade;
    double gate_fade;
    double response_fade;
    double joy_boost;
    double maybe_soft;
    int ascii_mode;
    int muted;
    int audio_available;
    int hover_yes;
    int hover_maybe;
    int hover_snd;
    int hover_replay;
    int hover_alt;
    int hover_ascii;

    Rect btn_yes;
    Rect btn_maybe;
    Rect btn_snd;
    Rect btn_replay;
    Rect btn_alt;
    Rect btn_ascii;

    Lily lilies[4];
    int lily_count;
    BaseLeaf base_leaves[10];
    int base_leaf_count;
    Lotus lotus;
    Star stars[MAX_STARS];
    Particle particles[MAX_PARTICLES];
    Ripple ripples[MAX_RIPPLES];
    int next_ripple;
    double last_ripple_t;
} AppState;

double clampd(double v, double lo, double hi);
double lerpd(double a, double b, double t);
double smoothstep01(double t);
double ease_out_cubic(double t);
double ease_in_out_cubic(double t);

void rng_seed(Rng *r, uint32_t seed);
double rng_next(Rng *r);

Vec3 vec3(double x, double y, double z);
Vec3 v3_add(Vec3 a, Vec3 b);
Vec3 v3_sub(Vec3 a, Vec3 b);
Vec3 v3_mul(Vec3 a, double s);
double v3_dot(Vec3 a, Vec3 b);
Vec3 v3_cross(Vec3 a, Vec3 b);
double v3_len(Vec3 a);
Vec3 v3_norm(Vec3 a);
Vec3 v3_mix(Vec3 a, Vec3 b, double t);

void frame3(Vec3 A, double spin, Vec3 *outU, Vec3 *outV);
Vec3 rot_to(Vec3 v, Vec3 from, Vec3 to);

RGB rgb_make(uint8_t r, uint8_t g, uint8_t b);
RGB rgb_mix(RGB a, RGB b, double t);
RGB rgb_scale(RGB c, double k);
uint32_t rgb_pack(RGB c);
RGB rgb_unpack(uint32_t p);

int fb_init(Framebuffer *fb, int w, int h);
void fb_free(Framebuffer *fb);
void fb_clear(Framebuffer *fb, RGB col);

void fb_put_px(Framebuffer *fb, int x, int y, float z, RGB col);
void fb_blend_px(Framebuffer *fb, int x, int y, RGB col, double alpha);
void fb_blend_px_z(Framebuffer *fb, int x, int y, float z, RGB col, double alpha);
void fb_add_glow_circle(Framebuffer *fb, double cx, double cy, double radius, RGB col, double strength);

void fb_fill_tri_z(Framebuffer *fb,
                   double x0, double y0, double z0, RGB c0,
                   double x1, double y1, double z1, RGB c1,
                   double x2, double y2, double z2, RGB c2,
                   double alpha);

void fb_fill_quad_z(Framebuffer *fb,
                    double x0, double y0, double z0, RGB c0,
                    double x1, double y1, double z1, RGB c1,
                    double x2, double y2, double z2, RGB c2,
                    double x3, double y3, double z3, RGB c3,
                    double alpha);

void fb_draw_line_z(Framebuffer *fb,
                    double x0, double y0, double z0,
                    double x1, double y1, double z1,
                    double thickness, RGB col, double alpha);

void fb_draw_ellipse_z(Framebuffer *fb,
                       double cx, double cy, double z,
                       double rx, double ry, double angle,
                       RGB col, double alpha);

void fb_fill_rect_blend(Framebuffer *fb, int x, int y, int w, int h, RGB col, double alpha);
void fb_post_bloom(Framebuffer *fb, double bloom_strength);
void fb_post_ascii(Framebuffer *fb, double time);
int fb_save_bmp(const Framebuffer *fb, const char *path);

void flowers_init(AppState *app);
double wind_amount(double t);
double sway_x(double y, double t);
double flutter_offset(uint32_t seed, double t);

void stem_point(const Stem *st, double u, double *ox, double *oy);
double stem_angle(const Stem *st, double u);

void draw_lily_world(Framebuffer *fb, const AppState *app, double t,
                     double ox, double oy, double scale, double z_base);
void draw_lotus_world(Framebuffer *fb, const AppState *app, double t,
                      double cx, double cy, double scale, double z_base, int reflection);

void garden_init(AppState *app);
void garden_update(AppState *app, double dt);
void garden_spawn_burst(AppState *app, int count, int celebration);
void garden_trigger_ripple(AppState *app, double x, double z, double max_r);
void garden_render(Framebuffer *fb, const AppState *app);

#endif

