#include "bouquet.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

int fb_init(Framebuffer *fb, int w, int h) {
    fb->w = w;
    fb->h = h;
    size_t count = (size_t)w * (size_t)h;
    fb->pixels = (uint32_t *)malloc(count * sizeof(uint32_t));
    fb->zbuf = (float *)malloc(count * sizeof(float));
    fb->glow_buf = (uint32_t *)malloc(count * sizeof(uint32_t));
    if (!fb->pixels || !fb->zbuf || !fb->glow_buf) {
        fb_free(fb);
        return 0;
    }
    fb_clear(fb, rgb_make(0, 0, 0));
    return 1;
}

void fb_free(Framebuffer *fb) {
    free(fb->pixels);
    free(fb->zbuf);
    free(fb->glow_buf);
    fb->pixels = NULL;
    fb->zbuf = NULL;
    fb->glow_buf = NULL;
}

void fb_clear(Framebuffer *fb, RGB col) {
    uint32_t p = rgb_pack(col);
    size_t n = (size_t)fb->w * (size_t)fb->h;
    for (size_t i = 0; i < n; i++) {
        fb->pixels[i] = p;
        fb->zbuf[i] = -1e9f;
    }
}

void fb_put_px(Framebuffer *fb, int x, int y, float z, RGB col) {
    if (x < 0 || x >= fb->w || y < 0 || y >= fb->h) return;
    int idx = y * fb->w + x;
    if (z >= fb->zbuf[idx]) {
        fb->zbuf[idx] = z;
        fb->pixels[idx] = rgb_pack(col);
    }
}

void fb_blend_px(Framebuffer *fb, int x, int y, RGB col, double alpha) {
    if (x < 0 || x >= fb->w || y < 0 || y >= fb->h) return;
    if (alpha <= 0.0) return;
    if (alpha >= 1.0) {
        fb->pixels[y * fb->w + x] = rgb_pack(col);
        return;
    }
    int idx = y * fb->w + x;
    RGB dst = rgb_unpack(fb->pixels[idx]);
    fb->pixels[idx] = rgb_pack(rgb_mix(dst, col, alpha));
}

void fb_blend_px_z(Framebuffer *fb, int x, int y, float z, RGB col, double alpha) {
    if (x < 0 || x >= fb->w || y < 0 || y >= fb->h) return;
    if (alpha <= 0.0) return;
    int idx = y * fb->w + x;
    if (z < fb->zbuf[idx]) return;
    if (alpha >= 0.999) {
        fb->zbuf[idx] = z;
        fb->pixels[idx] = rgb_pack(col);
        return;
    }
    RGB dst = rgb_unpack(fb->pixels[idx]);
    fb->pixels[idx] = rgb_pack(rgb_mix(dst, col, alpha));
    if (alpha > 0.72) {
        fb->zbuf[idx] = z;
    }
}

void fb_add_glow_circle(Framebuffer *fb, double cx, double cy, double radius, RGB col, double strength) {
    if (radius <= 0.5 || strength <= 0.0) return;
    int x0 = (int)floor(cx - radius);
    int x1 = (int)ceil(cx + radius);
    int y0 = (int)floor(cy - radius);
    int y1 = (int)ceil(cy + radius);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= fb->w) x1 = fb->w - 1;
    if (y1 >= fb->h) y1 = fb->h - 1;
    double inv_r2 = 1.0 / (radius * radius);
    for (int y = y0; y <= y1; y++) {
        double dy = (y + 0.5) - cy;
        double dy2 = dy * dy;
        for (int x = x0; x <= x1; x++) {
            double dx = (x + 0.5) - cx;
            double d2 = (dx * dx + dy2) * inv_r2;
            if (d2 >= 1.0) continue;
            double f = 1.0 - d2;
            double k = f * f * strength;
            int idx = y * fb->w + x;
            uint32_t p = fb->pixels[idx];
            int r = (int)((p >> 16) & 0xFF) + (int)(col.r * k);
            int g = (int)((p >> 8) & 0xFF) + (int)(col.g * k);
            int b = (int)(p & 0xFF) + (int)(col.b * k);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            fb->pixels[idx] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
}

static double edge_fn(double ax, double ay, double bx, double by, double px, double py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void fb_fill_tri_z(Framebuffer *fb,
                   double x0, double y0, double z0, RGB c0,
                   double x1, double y1, double z1, RGB c1,
                   double x2, double y2, double z2, RGB c2,
                   double alpha) {
    if (alpha <= 0.0) return;
    double area = edge_fn(x0, y0, x1, y1, x2, y2);
    if (fabs(area) < 1e-4) return;
    double inv_area = 1.0 / area;

    double minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    double maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    double miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    double maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);

    int ix0 = (int)floor(minx);
    int ix1 = (int)ceil(maxx);
    int iy0 = (int)floor(miny);
    int iy1 = (int)ceil(maxy);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 >= fb->w) ix1 = fb->w - 1;
    if (iy1 >= fb->h) iy1 = fb->h - 1;

    int sign = area > 0.0 ? 1 : -1;
    double eps = -0.02; // random gaps without this i give up

    for (int y = iy0; y <= iy1; y++) {
        double py = y + 0.5;
        for (int x = ix0; x <= ix1; x++) {
            double px = x + 0.5;
            double w0 = edge_fn(x1, y1, x2, y2, px, py) * inv_area;
            double w1 = edge_fn(x2, y2, x0, y0, px, py) * inv_area;
            double w2 = edge_fn(x0, y0, x1, y1, px, py) * inv_area;
            (void)sign;
            if (w0 < eps || w1 < eps || w2 < eps) continue;
            if (w0 < 0.0) w0 = 0.0;
            if (w1 < 0.0) w1 = 0.0;
            if (w2 < 0.0) w2 = 0.0;
            double s = w0 + w1 + w2;
            if (s > 0.0) { w0 /= s; w1 /= s; w2 /= s; }

            float z = (float)(w0 * z0 + w1 * z1 + w2 * z2);
            int idx = y * fb->w + x;
            if (z < fb->zbuf[idx]) continue;

            RGB col;
            col.r = (uint8_t)clampd(w0 * c0.r + w1 * c1.r + w2 * c2.r + 0.5, 0.0, 255.0);
            col.g = (uint8_t)clampd(w0 * c0.g + w1 * c1.g + w2 * c2.g + 0.5, 0.0, 255.0);
            col.b = (uint8_t)clampd(w0 * c0.b + w1 * c1.b + w2 * c2.b + 0.5, 0.0, 255.0);

            if (alpha >= 0.999) {
                fb->zbuf[idx] = z;
                fb->pixels[idx] = rgb_pack(col);
            } else {
                RGB dst = rgb_unpack(fb->pixels[idx]);
                fb->pixels[idx] = rgb_pack(rgb_mix(dst, col, alpha));
                if (alpha > 0.72) fb->zbuf[idx] = z;
            }
        }
    }
}

void fb_fill_quad_z(Framebuffer *fb,
                    double x0, double y0, double z0, RGB c0,
                    double x1, double y1, double z1, RGB c1,
                    double x2, double y2, double z2, RGB c2,
                    double x3, double y3, double z3, RGB c3,
                    double alpha) {
    fb_fill_tri_z(fb, x0, y0, z0, c0, x1, y1, z1, c1, x2, y2, z2, c2, alpha);
    fb_fill_tri_z(fb, x0, y0, z0, c0, x2, y2, z2, c2, x3, y3, z3, c3, alpha);
}

void fb_draw_line_z(Framebuffer *fb,
                    double x0, double y0, double z0,
                    double x1, double y1, double z1,
                    double thickness, RGB col, double alpha) {
    if (alpha <= 0.0 || thickness <= 0.0) return;
    double r = thickness * 0.5;
    double dx = x1 - x0;
    double dy = y1 - y0;
    double len2 = dx * dx + dy * dy;

    int ix0 = (int)floor((x0 < x1 ? x0 : x1) - r - 1.0);
    int ix1 = (int)ceil((x0 > x1 ? x0 : x1) + r + 1.0);
    int iy0 = (int)floor((y0 < y1 ? y0 : y1) - r - 1.0);
    int iy1 = (int)ceil((y0 > y1 ? y0 : y1) + r + 1.0);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 >= fb->w) ix1 = fb->w - 1;
    if (iy1 >= fb->h) iy1 = fb->h - 1;

    for (int y = iy0; y <= iy1; y++) {
        double py = y + 0.5;
        for (int x = ix0; x <= ix1; x++) {
            double px = x + 0.5;
            double t = len2 > 1e-6 ? clampd(((px - x0) * dx + (py - y0) * dy) / len2, 0.0, 1.0) : 0.0;
            double cx = x0 + dx * t;
            double cy = y0 + dy * t;
            double dist = sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
            if (dist > r + 0.5) continue;
            double cov = clampd(r + 0.5 - dist, 0.0, 1.0);
            float z = (float)lerpd(z0, z1, t);
            fb_blend_px_z(fb, x, y, z, col, alpha * cov);
        }
    }
}

void fb_draw_ellipse_z(Framebuffer *fb,
                       double cx, double cy, double z,
                       double rx, double ry, double angle,
                       RGB col, double alpha) {
    if (rx <= 0.1 || ry <= 0.1 || alpha <= 0.0) return;
    double ca = cos(-angle), sa = sin(-angle);
    double bound = rx > ry ? rx : ry;
    int ix0 = (int)floor(cx - bound - 1.0);
    int ix1 = (int)ceil(cx + bound + 1.0);
    int iy0 = (int)floor(cy - bound - 1.0);
    int iy1 = (int)ceil(cy + bound + 1.0);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 >= fb->w) ix1 = fb->w - 1;
    if (iy1 >= fb->h) iy1 = fb->h - 1;

    for (int y = iy0; y <= iy1; y++) {
        double dy = (y + 0.5) - cy;
        for (int x = ix0; x <= ix1; x++) {
            double dx = (x + 0.5) - cx;
            double lx = (dx * ca - dy * sa) / rx;
            double ly = (dx * sa + dy * ca) / ry;
            double d = lx * lx + ly * ly;
            if (d > 1.0) continue;
            double edge = clampd((1.0 - d) * 3.5, 0.0, 1.0);
            fb_blend_px_z(fb, x, y, (float)z, col, alpha * edge);
        }
    }
}

void fb_fill_rect_blend(Framebuffer *fb, int x, int y, int w, int h, RGB col, double alpha) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > fb->w ? fb->w : x + w;
    int y1 = y + h > fb->h ? fb->h : y + h;
    for (int py = y0; py < y1; py++) {
        for (int px = x0; px < x1; px++) {
            fb_blend_px(fb, px, py, col, alpha);
        }
    }
}

void fb_post_bloom(Framebuffer *fb, double bloom_strength) {
    if (bloom_strength <= 0.001) return;
    int w = fb->w, h = fb->h;
    int gw = w / 2, gh = h / 2;

    for (int y = 0; y < gh; y++) {
        for (int x = 0; x < gw; x++) {
            uint32_t p = fb->pixels[(y * 2) * w + (x * 2)];
            int r = (p >> 16) & 0xFF;
            int g = (p >> 8) & 0xFF;
            int b = p & 0xFF;
            int lum = (r * 3 + g * 6 + b) / 10;
            int thresh = 198;
            if (lum > thresh) {
                double f = (double)(lum - thresh) / (255.0 - thresh);
                f = f * f;
                int er = (int)(r * f);
                int eg = (int)(g * f);
                int eb = (int)(b * f);
                fb->glow_buf[y * gw + x] = ((uint32_t)er << 16) | ((uint32_t)eg << 8) | (uint32_t)eb;
            } else {
                fb->glow_buf[y * gw + x] = 0;
            }
        }
    }

    uint32_t *tmp = fb->glow_buf + (size_t)gw * (size_t)gh;
    for (int y = 0; y < gh; y++) {
        for (int x = 0; x < gw; x++) {
            int sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int k = -4; k <= 4; k++) {
                int sx = x + k;
                if (sx >= 0 && sx < gw) {
                    uint32_t p = fb->glow_buf[y * gw + sx];
                    sr += (p >> 16) & 0xFF;
                    sg += (p >> 8) & 0xFF;
                    sb += p & 0xFF;
                    cnt++;
                }
            }
            tmp[y * gw + x] = ((uint32_t)(sr / cnt) << 16) | ((uint32_t)(sg / cnt) << 8) | (uint32_t)(sb / cnt);
        }
    }
    for (int y = 0; y < gh; y++) {
        for (int x = 0; x < gw; x++) {
            int sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int k = -4; k <= 4; k++) {
                int sy = y + k;
                if (sy >= 0 && sy < gh) {
                    uint32_t p = tmp[sy * gw + x];
                    sr += (p >> 16) & 0xFF;
                    sg += (p >> 8) & 0xFF;
                    sb += p & 0xFF;
                    cnt++;
                }
            }
            fb->glow_buf[y * gw + x] = ((uint32_t)(sr / cnt) << 16) | ((uint32_t)(sg / cnt) << 8) | (uint32_t)(sb / cnt);
        }
    }

    for (int y = 0; y < h; y++) {
        int gy = y >> 1;
        for (int x = 0; x < w; x++) {
            int gx = x >> 1;
            uint32_t gp = fb->glow_buf[gy * gw + gx];
            if (!gp) continue;
            uint32_t p = fb->pixels[y * w + x];
            int r = (int)((p >> 16) & 0xFF) + (int)(((gp >> 16) & 0xFF) * bloom_strength);
            int g = (int)((p >> 8) & 0xFF) + (int)(((gp >> 8) & 0xFF) * bloom_strength);
            int b = (int)(p & 0xFF) + (int)((gp & 0xFF) * bloom_strength);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            fb->pixels[y * w + x] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
}

// ascii mode from original repo
static float cell_hash(int cx, int cy) {
    double s = sin((double)cx * 127.1 + (double)cy * 311.7) * 43758.5453;
    return (float)(s - floor(s));
}

static const uint8_t ASCII_GLYPHS[10][5] = {
    { 0x0, 0x0, 0x0, 0x0, 0x0 },
    { 0x0, 0x0, 0x0, 0x0, 0x4 },
    { 0x0, 0x4, 0x0, 0x4, 0x0 },
    { 0x0, 0x0, 0xE, 0x0, 0x0 },
    { 0x0, 0xE, 0x0, 0xE, 0x0 },
    { 0x0, 0x4, 0xE, 0x4, 0x0 },
    { 0xA, 0x4, 0xE, 0x4, 0xA },
    { 0xA, 0xF, 0xA, 0xF, 0xA },
    { 0x6, 0x9, 0x6, 0x9, 0x7 },
    { 0xF, 0x9, 0xF, 0xD, 0xF },
};

void fb_post_ascii(Framebuffer *fb, double time) {
    (void)time;
    const int cw = 4, ch = 5;
    int w = fb->w, h = fb->h;
    int cols = w / cw;
    int rows = h / ch;

    for (int cy = 0; cy < rows; cy++) {
        for (int cx = 0; cx < cols; cx++) {
            int sx = cx * cw + cw / 2;
            int sy = cy * ch + ch / 2;
            uint32_t p = fb->pixels[sy * w + sx];
            double r = ((p >> 16) & 0xFF) / 255.0;
            double g = ((p >> 8) & 0xFF) / 255.0;
            double b = (p & 0xFF) / 255.0;
            double m = r > g ? (r > b ? r : b) : (g > b ? g : b);
            if (m < 0.16) {
                for (int dy = 0; dy < ch; dy++)
                    for (int dx = 0; dx < cw; dx++)
                        fb->pixels[(cy * ch + dy) * w + (cx * cw + dx)] = 0x05090E;
                continue;
            }

            if (cy < (int)(rows * 0.62) && m < 0.28) {
                double fade_sky = (m - 0.16) / 0.12;
                int lvl_s = (fade_sky > 0.55) ? 1 : 0;
                for (int dy = 0; dy < ch; dy++) {
                    uint8_t rowbits = ASCII_GLYPHS[lvl_s][dy];
                    for (int dx = 0; dx < cw; dx++) {
                        int on = (rowbits >> (3 - dx)) & 1;
                        uint32_t col = on ? 0x162A34 : 0x05090E;
                        fb->pixels[(cy * ch + dy) * w + (cx * cw + dx)] = col;
                    }
                }
                continue;
            }
            double v = pow(m, 0.62);
            double jitter = (cell_hash(cx, cy) - 0.5) * 1.1;
            int lvl = 1 + (int)clampd(floor(v * 9.0 + jitter), 0.0, 8.0);
            double lum = 0.299 * r + 0.587 * g + 0.114 * b;

            double satk = 1.15;
            double sr = clampd(lum + (r - lum) * satk, 0.0, 1.0);
            double sg = clampd(lum + (g - lum) * satk, 0.0, 1.0);
            double sb = clampd(lum + (b - lum) * satk, 0.0, 1.0);
            double norm_k = 1.0 / m;
            if (norm_k > 1.36) norm_k = 1.36;
            double jit = 0.82 + 0.36 * cell_hash(cx * 3 + 5, cy * 7 + 1);
            sr *= norm_k * jit;
            sg *= norm_k * jit;
            sb *= norm_k * jit;

            for (int dy = 0; dy < ch; dy++) {
                uint8_t rowbits = ASCII_GLYPHS[lvl][dy];
                for (int dx = 0; dx < cw; dx++) {
                    int on = (rowbits >> (3 - dx)) & 1;
                    double mult = on ? 1.28 : 0.26;
                    int ir = (int)clampd(sr * mult * 255.0, 0.0, 255.0);
                    int ig = (int)clampd(sg * mult * 255.0, 0.0, 255.0);
                    int ib = (int)clampd(sb * mult * 255.0, 0.0, 255.0);
                    fb->pixels[(cy * ch + dy) * w + (cx * cw + dx)] =
                        ((uint32_t)ir << 16) | ((uint32_t)ig << 8) | (uint32_t)ib;
                }
            }
        }
    }
}

int fb_save_bmp(const Framebuffer *fb, const char *path) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return 0;

    int row_bytes = fb->w * 3;
    int pad = (4 - (row_bytes % 4)) % 4;
    int img_size = (row_bytes + pad) * fb->h;
    int file_size = 54 + img_size;

    uint8_t hdr[54];
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = (uint8_t)(file_size);
    hdr[3] = (uint8_t)(file_size >> 8);
    hdr[4] = (uint8_t)(file_size >> 16);
    hdr[5] = (uint8_t)(file_size >> 24);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = (uint8_t)(fb->w);
    hdr[19] = (uint8_t)(fb->w >> 8);
    hdr[20] = (uint8_t)(fb->w >> 16);
    hdr[21] = (uint8_t)(fb->w >> 24);
    hdr[22] = (uint8_t)(fb->h);
    hdr[23] = (uint8_t)(fb->h >> 8);
    hdr[24] = (uint8_t)(fb->h >> 16);
    hdr[25] = (uint8_t)(fb->h >> 24);
    hdr[26] = 1;
    hdr[28] = 24;
    hdr[34] = (uint8_t)(img_size);
    hdr[35] = (uint8_t)(img_size >> 8);
    hdr[36] = (uint8_t)(img_size >> 16);
    hdr[37] = (uint8_t)(img_size >> 24);

    fwrite(hdr, 1, 54, fp);
    uint8_t zeros[3] = { 0, 0, 0 };
    for (int y = fb->h - 1; y >= 0; y--) {
        for (int x = 0; x < fb->w; x++) {
            uint32_t p = fb->pixels[y * fb->w + x];
            uint8_t bgr[3] = { (uint8_t)(p & 0xFF), (uint8_t)((p >> 8) & 0xFF), (uint8_t)((p >> 16) & 0xFF) };
            fwrite(bgr, 1, 3, fp);
        }
        if (pad > 0) fwrite(zeros, 1, (size_t)pad, fp);
    }
    fclose(fp);
    return 1;
}

