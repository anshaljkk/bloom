#include "bouquet.h"
#include <math.h>

double clampd(double v, double lo, double hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

double lerpd(double a, double b, double t) {
    return a + (b - a) * t;
}

double smoothstep01(double t) {
    t = clampd(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double ease_out_cubic(double t) {
    t = clampd(t, 0.0, 1.0);
    double inv = 1.0 - t;
    return 1.0 - inv * inv * inv;
}

double ease_in_out_cubic(double t) {
    t = clampd(t, 0.0, 1.0);
    if (t < 0.5) {
        return 4.0 * t * t * t;
    }
    double p = -2.0 * t + 2.0;
    return 1.0 - (p * p * p) * 0.5;
}

// copied from bouquet.html dont touch
void rng_seed(Rng *r, uint32_t seed) {
    r->state = seed;
}

double rng_next(Rng *r) {
    r->state += 0x6D2B79F5u;
    uint32_t t = r->state;
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (double)(t ^ (t >> 14)) / 4294967296.0;
}

Vec3 vec3(double x, double y, double z) {
    Vec3 v = { x, y, z };
    return v;
}

Vec3 v3_add(Vec3 a, Vec3 b) {
    return vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

Vec3 v3_sub(Vec3 a, Vec3 b) {
    return vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

Vec3 v3_mul(Vec3 a, double s) {
    return vec3(a.x * s, a.y * s, a.z * s);
}

double v3_dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 v3_cross(Vec3 a, Vec3 b) {
    return vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

double v3_len(Vec3 a) {
    return sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
}

Vec3 v3_norm(Vec3 a) {
    double l = v3_len(a);
    if (l < 1e-12) return vec3(0.0, 0.0, 1.0);
    double inv = 1.0 / l;
    return vec3(a.x * inv, a.y * inv, a.z * inv);
}

Vec3 v3_mix(Vec3 a, Vec3 b, double t) {
    return vec3(lerpd(a.x, b.x, t), lerpd(a.y, b.y, t), lerpd(a.z, b.z, t));
}

void frame3(Vec3 A, double spin, Vec3 *outU, Vec3 *outV) {
    double blend = smoothstep01((fabs(A.z) - 0.75) / 0.22);
    Vec3 ref = v3_norm(v3_mix(vec3(0.0, 0.0, 1.0), vec3(0.0, -1.0, 0.0), blend));
    Vec3 U = v3_norm(v3_cross(A, ref));
    Vec3 V = v3_cross(A, U);
    double c = cos(spin);
    double s = sin(spin);
    *outU = v3_add(v3_mul(U, c), v3_mul(V, s));
    *outV = v3_add(v3_mul(U, -s), v3_mul(V, c));
}

Vec3 rot_to(Vec3 v, Vec3 from, Vec3 to) {
    Vec3 k0 = v3_cross(from, to);
    double sn = v3_len(k0);
    double cs = v3_dot(from, to);
    if (sn < 1e-6) return v;
    Vec3 k = v3_mul(k0, 1.0 / sn);
    Vec3 t1 = v3_mul(v, cs);
    Vec3 t2 = v3_mul(v3_cross(k, v), sn);
    Vec3 t3 = v3_mul(k, v3_dot(k, v) * (1.0 - cs));
    return v3_add(v3_add(t1, t2), t3);
}

RGB rgb_make(uint8_t r, uint8_t g, uint8_t b) {
    RGB c = { r, g, b };
    return c;
}

RGB rgb_mix(RGB a, RGB b, double t) {
    t = clampd(t, 0.0, 1.0);
    RGB out;
    out.r = (uint8_t)clampd(lerpd((double)a.r, (double)b.r, t) + 0.5, 0.0, 255.0);
    out.g = (uint8_t)clampd(lerpd((double)a.g, (double)b.g, t) + 0.5, 0.0, 255.0);
    out.b = (uint8_t)clampd(lerpd((double)a.b, (double)b.b, t) + 0.5, 0.0, 255.0);
    return out;
}

RGB rgb_scale(RGB c, double k) {
    RGB out;
    out.r = (uint8_t)clampd((double)c.r * k + 0.5, 0.0, 255.0);
    out.g = (uint8_t)clampd((double)c.g * k + 0.5, 0.0, 255.0);
    out.b = (uint8_t)clampd((double)c.b * k + 0.5, 0.0, 255.0);
    return out;
}

uint32_t rgb_pack(RGB c) {
    return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | (uint32_t)c.b;
}

RGB rgb_unpack(uint32_t p) {
    RGB c = { (uint8_t)((p >> 16) & 0xFF), (uint8_t)((p >> 8) & 0xFF), (uint8_t)(p & 0xFF) };
    return c;
}

