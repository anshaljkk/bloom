#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bouquet.h"

static AppState g_app;
static Framebuffer g_fb;
static BITMAPINFO g_bmi;
static HFONT g_font_gate_title = NULL;
static HFONT g_font_gate_sub   = NULL;
static HFONT g_font_proposal   = NULL;
static HFONT g_font_sub        = NULL;
static HFONT g_font_btn        = NULL;
static HFONT g_font_chip       = NULL;
static int g_win_w = WIN_DEFAULT_W;
static int g_win_h = WIN_DEFAULT_H;
static int g_mouse_x = -1;
static int g_mouse_y = -1;
static int g_music_started = 0;

static int pt_in_rect(int px, int py, Rect r) {
    return (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h);
}

static COLORREF rgb_to_cref(RGB c) {
    return RGB(c.r, c.g, c.b);
}

static int file_exists(const char *path) {
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

// mac demarco
static void audio_init(AppState *app) {
    const char *candidates[3] = {
        "no_other_heart.mp3",
        "C:\\Users\\Anshal\\Downloads\\Mac DeMarco No Other Heart (Official Audio).mp3",
        "bouquet-audio.mp3"
    };
    const char *found = NULL;
    for (int i = 0; i < 3; i++) {
        if (file_exists(candidates[i])) {
            found = candidates[i];
            break;
        }
    }
    if (!found) {
        app->audio_available = 0;
        app->muted = 1;
        return;
    }

    char full[MAX_PATH];
    GetFullPathNameA(found, MAX_PATH, full, NULL);
    char cmd[MAX_PATH + 128];
    snprintf(cmd, sizeof(cmd), "open \"%s\" type mpegvideo alias bgm", full);
    if (mciSendStringA(cmd, NULL, 0, NULL) == 0) {
        mciSendStringA("setaudio bgm volume to 820", NULL, 0, NULL);
        app->audio_available = 1;
        app->muted = 0;
    } else {
        app->audio_available = 0;
        app->muted = 1;
    }
}

static void audio_play_from_start(AppState *app) {
    if (!app->audio_available || app->muted) return;
    mciSendStringA("seek bgm to start", NULL, 0, NULL);
    mciSendStringA("play bgm repeat", NULL, 0, NULL);
    g_music_started = 1;
}

static void audio_toggle_mute(AppState *app) {
    if (!app->audio_available) return;
    app->muted = !app->muted;
    if (app->muted) {
        mciSendStringA("pause bgm", NULL, 0, NULL);
    } else {
        if (!g_music_started) {
            audio_play_from_start(app);
        } else {
            mciSendStringA("resume bgm", NULL, 0, NULL);
        }
    }
}

static void audio_close(void) {
    if (g_app.audio_available) {
        mciSendStringA("stop bgm", NULL, 0, NULL);
        mciSendStringA("close bgm", NULL, 0, NULL);
    }
}

static HFONT make_font(int height, int weight, int italic, const wchar_t *face) {
    return CreateFontW(
        height, 0, 0, 0, weight,
        italic ? TRUE : FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face
    );
}

static void create_fonts(int win_h) {
    if (g_font_gate_title) DeleteObject(g_font_gate_title);
    if (g_font_gate_sub)   DeleteObject(g_font_gate_sub);
    if (g_font_proposal)   DeleteObject(g_font_proposal);
    if (g_font_sub)        DeleteObject(g_font_sub);
    if (g_font_btn)        DeleteObject(g_font_btn);
    if (g_font_chip)       DeleteObject(g_font_chip);

    double s = (double)win_h / 720.0;
    if (s < 0.65) s = 0.65;
    if (s > 1.8)  s = 1.8;

    g_font_gate_title = make_font((int)(-62 * s), FW_NORMAL, 1, L"Georgia");
    g_font_gate_sub   = make_font((int)(-14 * s), FW_MEDIUM, 0, L"Consolas");
    g_font_proposal   = make_font((int)(-38 * s), FW_NORMAL, 1, L"Georgia");
    g_font_sub        = make_font((int)(-21 * s), FW_NORMAL, 1, L"Georgia");
    g_font_btn        = make_font((int)(-18 * s), FW_SEMIBOLD, 0, L"Georgia");
    g_font_chip       = make_font((int)(-13 * s), FW_NORMAL, 0, L"Consolas");
}

static void app_init(AppState *app) {
    memset(app, 0, sizeof(*app));
    app->state = SCENE_GATE;
    app->gate_fade = 1.0;
    flowers_init(app);
    garden_init(app);
}

static void app_open_gate(AppState *app) {
    if (app->state != SCENE_GATE) return;
    app->state = SCENE_BLOOM;
    app->bloom_t = 0.0;
    app->response_fade = 0.0;
    app->proposal_fade = 0.0;
    audio_play_from_start(app);
    garden_spawn_burst(app, 14, 0);
}

static void app_replay(AppState *app) {
    app->state = SCENE_BLOOM;
    app->bloom_t = 0.0;
    app->proposal_fade = 0.0;
    app->response_fade = 0.0;
    app->joy_boost *= 0.2;
    app->maybe_soft *= 0.2;
    garden_spawn_burst(app, 10, 0);
    if (app->audio_available && !app->muted) {
        audio_play_from_start(app);
    }
}

static void app_choose_yes(AppState *app) {
    app->state = SCENE_YES;
    app->response_fade = 0.0;
    garden_spawn_burst(app, 42, 1);
    garden_trigger_ripple(app, 398.0, 272.0, 62.0);
}

static void app_choose_maybe(AppState *app) {
    app->state = SCENE_MAYBE;
    app->response_fade = 0.0;
    garden_trigger_ripple(app, 398.0, 272.0, 56.0);
    garden_spawn_burst(app, 12, 0);
}

static void app_update(AppState *app, double dt) {
    if (dt > 0.05) dt = 0.05;
    app->time += dt;

    if (app->state == SCENE_GATE) {
        app->gate_fade = lerpd(app->gate_fade, 1.0, dt * 4.0);
    } else {
        app->gate_fade = lerpd(app->gate_fade, 0.0, dt * 2.2);
        app->bloom_t += dt;

        if (app->bloom_t > 2.2 && app->bloom_t < 4.5 && fmod(app->bloom_t, 0.35) < dt) {
            garden_spawn_burst(app, 2, 0);
        }

        if (app->state == SCENE_BLOOM && app->bloom_t >= 4.75) {
            app->state = SCENE_PROPOSAL;
        }
        if (app->state == SCENE_PROPOSAL) {
            app->proposal_fade = clampd(app->proposal_fade + dt * 0.68, 0.0, 1.0);
        }
        if (app->state == SCENE_YES) {
            app->response_fade = clampd(app->response_fade + dt * 0.85, 0.0, 1.0);
            app->joy_boost = clampd(app->joy_boost + dt * 0.75, 0.0, 1.0);
            app->maybe_soft = clampd(app->maybe_soft - dt * 1.2, 0.0, 1.0);
        }
        if (app->state == SCENE_MAYBE) {
            app->response_fade = clampd(app->response_fade + dt * 0.85, 0.0, 1.0);
            app->maybe_soft = clampd(app->maybe_soft + dt * 0.85, 0.0, 1.0);
        }
    }

    garden_update(app, dt);
}

static void draw_text_shadowed(HDC hdc, const wchar_t *text, RECT *rc, UINT fmt,
                               RGB fg, RGB shadow, int offset) {
    RECT sh = *rc;
    sh.left += offset;
    sh.top += offset;
    sh.right += offset;
    sh.bottom += offset;
    SetTextColor(hdc, rgb_to_cref(shadow));
    DrawTextW(hdc, text, -1, &sh, fmt);
    SetTextColor(hdc, rgb_to_cref(fg));
    DrawTextW(hdc, text, -1, rc, fmt);
}

static void draw_pixel_button(HDC hdc, Rect r, const wchar_t *label,
                              HFONT font, int hovered, int primary, double fade) {
    if (fade <= 0.02) return;

    RGB bg_base   = primary ? rgb_make(76, 68, 46)  : rgb_make(24, 42, 48);
    RGB bg_hover  = primary ? rgb_make(108, 92, 56) : rgb_make(38, 62, 68);
    RGB brd_base  = primary ? rgb_make(226, 198, 128) : rgb_make(182, 202, 196);
    RGB brd_hover = primary ? rgb_make(252, 232, 168) : rgb_make(230, 240, 232);
    RGB txt_base  = primary ? rgb_make(255, 246, 224) : rgb_make(232, 238, 232);
    RGB sky_bg    = rgb_make(16, 30, 42);

    RGB bg  = rgb_mix(sky_bg, hovered ? bg_hover : bg_base, (hovered ? 0.90 : 0.78) * fade);
    RGB brd = rgb_mix(sky_bg, hovered ? brd_hover : brd_base, fade);
    RGB fg  = rgb_mix(sky_bg, txt_base, fade);

    HBRUSH sh_br = CreateSolidBrush(rgb_to_cref(rgb_make(8, 16, 22)));
    RECT sh_rc = { r.x + 2, r.y + 3, r.x + r.w + 2, r.y + r.h + 3 };
    FillRect(hdc, &sh_rc, sh_br);
    DeleteObject(sh_br);

    HBRUSH br = CreateSolidBrush(rgb_to_cref(bg));
    RECT body = { r.x, r.y, r.x + r.w, r.y + r.h };
    FillRect(hdc, &body, br);
    DeleteObject(br);

    HBRUSH bb = CreateSolidBrush(rgb_to_cref(brd));
    RECT top = { r.x + 2, r.y, r.x + r.w - 2, r.y + 2 };
    RECT bot = { r.x + 2, r.y + r.h - 2, r.x + r.w - 2, r.y + r.h };
    RECT lft = { r.x, r.y + 2, r.x + 2, r.y + r.h - 2 };
    RECT rgt = { r.x + r.w - 2, r.y + 2, r.x + r.w, r.y + r.h - 2 };
    FillRect(hdc, &top, bb);
    FillRect(hdc, &bot, bb);
    FillRect(hdc, &lft, bb);
    FillRect(hdc, &rgt, bb);
    DeleteObject(bb);

    RGB hi = rgb_mix(bg, rgb_make(255, 250, 232), hovered ? 0.25 : 0.14);
    HBRUSH hb = CreateSolidBrush(rgb_to_cref(hi));
    RECT hirc = { r.x + 2, r.y + 2, r.x + r.w - 2, r.y + 4 };
    FillRect(hdc, &hirc, hb);
    DeleteObject(hb);

    SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    RECT trc = { r.x, r.y - 1, r.x + r.w, r.y + r.h };
    draw_text_shadowed(hdc, label, &trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                       fg, rgb_make(10, 18, 22), 1);
}

static void draw_corner_chip(HDC hdc, Rect r, const wchar_t *label, int hovered, int active) {
    RGB bg = hovered ? rgb_make(34, 54, 62) : rgb_make(18, 30, 38);
    RGB brd = (active || hovered) ? rgb_make(216, 198, 146) : rgb_make(104, 128, 130);
    RGB fg = (active || hovered) ? rgb_make(246, 238, 218) : rgb_make(188, 204, 202);

    HBRUSH br = CreateSolidBrush(rgb_to_cref(bg));
    RECT rc = { r.x, r.y, r.x + r.w, r.y + r.h };
    FillRect(hdc, &rc, br);
    DeleteObject(br);

    HBRUSH bb = CreateSolidBrush(rgb_to_cref(brd));
    FrameRect(hdc, &rc, bb);
    DeleteObject(bb);

    SelectObject(hdc, g_font_chip);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, rgb_to_cref(fg));
    DrawTextW(hdc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void render_to_dc(HDC hdc, int w, int h, AppState *app) {

    garden_render(&g_fb, app);

    double sx = (double)w / (double)FB_W;
    double sy = (double)h / (double)FB_H;
    double s = sx < sy ? sx : sy;
    int dw = (int)floor(FB_W * s + 0.5);
    int dh = (int)floor(FB_H * s + 0.5);
    int dx = (w - dw) / 2;
    int dy = (h - dh) / 2;

    if (dx > 0 || dy > 0) {
        HBRUSH black = CreateSolidBrush(RGB(6, 12, 16));
        RECT all = { 0, 0, w, h };
        FillRect(hdc, &all, black);
        DeleteObject(black);
    }

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, dx, dy, dw, dh,
                  0, 0, FB_W, FB_H,
                  g_fb.pixels, &g_bmi, DIB_RGB_COLORS, SRCCOPY);

    double ui_s = (double)dh / 720.0;
    if (ui_s < 0.65) ui_s = 0.65;
    int cx = dx + dw / 2;

    memset(&app->btn_yes, 0, sizeof(Rect));
    memset(&app->btn_maybe, 0, sizeof(Rect));
    memset(&app->btn_replay, 0, sizeof(Rect));
    memset(&app->btn_alt, 0, sizeof(Rect));

    SetBkMode(hdc, TRANSPARENT);

    if (app->state == SCENE_GATE) {
        double pulse = 0.62 + 0.28 * sin(app->time * 2.5);
        RECT rc_t = { dx, dy + (int)(dh * 0.32), dx + dw, dy + (int)(dh * 0.46) };
        SelectObject(hdc, g_font_gate_title);
        draw_text_shadowed(hdc, L"for you", &rc_t, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           rgb_make(248, 240, 224), rgb_make(8, 16, 22), 2);

        RECT rc_s = { dx, dy + (int)(dh * 0.46), dx + dw, dy + (int)(dh * 0.52) };
        SelectObject(hdc, g_font_gate_sub);
        RGB sub_col = rgb_mix(rgb_make(36, 56, 62), rgb_make(236, 228, 208), pulse);
        draw_text_shadowed(hdc, L"C L I C K   T O   O P E N", &rc_s,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           sub_col, rgb_make(8, 16, 22), 1);
    } else if (app->state == SCENE_PROPOSAL) {
        double f = smoothstep01(app->proposal_fade);
        int lift = (int)((1.0 - f) * 10.0 * ui_s);
        RGB sky_ref = rgb_make(14, 26, 38);
        RGB title_col = rgb_mix(sky_ref, rgb_make(252, 244, 228), f);

        RECT rc_q = { dx + (int)(40 * ui_s), dy + (int)(36 * ui_s) + lift,
                      dx + dw - (int)(40 * ui_s), dy + (int)(98 * ui_s) + lift };
        SelectObject(hdc, g_font_proposal);
        draw_text_shadowed(hdc, L"Ruhi, will you go on a date with me in Minecraft?", &rc_q,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           title_col, rgb_make(8, 16, 22), 2);

        int bw = (int)(136 * ui_s);
        int bh = (int)(42 * ui_s);
        int gap = (int)(22 * ui_s);
        int by = dy + (int)(110 * ui_s) + lift;

        app->btn_yes.x = cx - bw - gap / 2;
        app->btn_yes.y = by;
        app->btn_yes.w = bw;
        app->btn_yes.h = bh;

        app->btn_maybe.x = cx + gap / 2;
        app->btn_maybe.y = by;
        app->btn_maybe.w = bw;
        app->btn_maybe.h = bh;

        draw_pixel_button(hdc, app->btn_yes, L"Yes!", g_font_btn, app->hover_yes, 1, f);
        draw_pixel_button(hdc, app->btn_maybe, L"Maybe :)", g_font_btn, app->hover_maybe, 0, f);
    } else if (app->state == SCENE_YES) {
        double f = smoothstep01(app->response_fade);
        int lift = (int)((1.0 - f) * 8.0 * ui_s);
        RGB sky_ref = rgb_make(14, 26, 38);
        RGB title_col = rgb_mix(sky_ref, rgb_make(255, 240, 200), f);
        RGB sub_col   = rgb_mix(sky_ref, rgb_make(236, 234, 224), f);

        RECT rc_q = { dx, dy + (int)(34 * ui_s) + lift, dx + dw, dy + (int)(86 * ui_s) + lift };
        SelectObject(hdc, g_font_proposal);
        draw_text_shadowed(hdc, L"You just made my day, Ruhi.", &rc_q,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           title_col, rgb_make(8, 16, 22), 2);

        RECT rc_sub = { dx, dy + (int)(84 * ui_s) + lift, dx + dw, dy + (int)(118 * ui_s) + lift };
        SelectObject(hdc, g_font_sub);
        draw_text_shadowed(hdc, L"I'll plan something lovely for us.", &rc_sub,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           sub_col, rgb_make(8, 16, 22), 1);

        int bw = (int)(146 * ui_s);
        int bh = (int)(34 * ui_s);
        app->btn_replay.x = cx - bw / 2;
        app->btn_replay.y = dy + (int)(128 * ui_s) + lift;
        app->btn_replay.w = bw;
        app->btn_replay.h = bh;
        draw_pixel_button(hdc, app->btn_replay, L"Replay bloom", g_font_chip, app->hover_replay, 0, f * 0.92);
    } else if (app->state == SCENE_MAYBE) {
        double f = smoothstep01(app->response_fade);
        int lift = (int)((1.0 - f) * 8.0 * ui_s);
        RGB sky_ref = rgb_make(14, 26, 38);
        RGB title_col = rgb_mix(sky_ref, rgb_make(244, 238, 224), f);
        RGB sub_col   = rgb_mix(sky_ref, rgb_make(216, 226, 220), f);

        RECT rc_q = { dx, dy + (int)(32 * ui_s) + lift, dx + dw, dy + (int)(82 * ui_s) + lift };
        SelectObject(hdc, g_font_proposal);
        draw_text_shadowed(hdc, L"No rush at all, Ruhi.", &rc_q,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           title_col, rgb_make(8, 16, 22), 2);

        RECT rc_sub = { dx, dy + (int)(80 * ui_s) + lift, dx + dw, dy + (int)(114 * ui_s) + lift };
        SelectObject(hdc, g_font_sub);
        draw_text_shadowed(hdc, L"Glad you liked the flowers \u2014 the offer stays open anytime.", &rc_sub,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                           sub_col, rgb_make(8, 16, 22), 1);

        int bw1 = (int)(152 * ui_s);
        int bw2 = (int)(110 * ui_s);
        int bh  = (int)(36 * ui_s);
        int gap = (int)(16 * ui_s);
        int total_w = bw1 + gap + bw2;
        int by = dy + (int)(124 * ui_s) + lift;

        app->btn_alt.x = cx - total_w / 2;
        app->btn_alt.y = by;
        app->btn_alt.w = bw1;
        app->btn_alt.h = bh;

        app->btn_replay.x = app->btn_alt.x + bw1 + gap;
        app->btn_replay.y = by;
        app->btn_replay.w = bw2;
        app->btn_replay.h = bh;

        draw_pixel_button(hdc, app->btn_alt, L"Actually, Yes!", g_font_btn, app->hover_alt, 1, f);
        draw_pixel_button(hdc, app->btn_replay, L"Replay", g_font_chip, app->hover_replay, 0, f);
    }

    int chip_h = (int)(26 * ui_s);
    int pad = (int)(14 * ui_s);
    // removed ascii toggle button, code is still in renderer.c if needed

    if (app->audio_available) {
        int sw = (int)(100 * ui_s);
        app->btn_snd.x = dx + dw - sw - pad;
        app->btn_snd.y = dy + dh - chip_h - pad;
        app->btn_snd.w = sw;
        app->btn_snd.h = chip_h;
        draw_corner_chip(hdc, app->btn_snd,
                         app->muted ? L"MUTED [M]" : L"MUSIC [M]",
                         app->hover_snd, !app->muted);
    }
}

static int save_dc_bmp(HBITMAP hbmp, int w, int h, const char *path) {
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 24;
    bi.bmiHeader.biCompression = BI_RGB;

    int row_bytes = ((w * 3 + 3) / 4) * 4;
    int img_size = row_bytes * h;
    uint8_t *buf = (uint8_t *)malloc((size_t)img_size);
    if (!buf) return 0;

    HDC hdc = GetDC(NULL);
    GetDIBits(hdc, hbmp, 0, (UINT)h, buf, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, hdc);

    FILE *fp = fopen(path, "wb");
    if (!fp) { free(buf); return 0; }
    BITMAPFILEHEADER bfh;
    memset(&bfh, 0, sizeof(bfh));
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + (DWORD)img_size;
    fwrite(&bfh, sizeof(bfh), 1, fp);
    fwrite(&bi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, fp);
    fwrite(buf, 1, (size_t)img_size, fp);
    fclose(fp);
    free(buf);
    return 1;
}

static int dump_frames_mode(const char *outdir) {
    int w = 1280, h = 720;
    create_fonts(h);
    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP hbmp = CreateCompatibleBitmap(screen, w, h);
    HBITMAP old = (HBITMAP)SelectObject(mem, hbmp);
    ReleaseDC(NULL, screen);

    typedef struct {
        const char *name;
        SceneState st;
        double bloom_t;
        double t;
        double gate_f, prop_f, resp_f, joy;
        int ascii;
    } Shot;

    static const Shot shots[] = {
        { "01_gate.bmp",     SCENE_GATE,     0.0, 2.0, 1.0, 0.0, 0.0, 0.0, 0 },
        { "02_growing.bmp",  SCENE_BLOOM,    1.9, 3.0, 0.0, 0.0, 0.0, 0.0, 0 },
        { "03_bloom.bmp",    SCENE_BLOOM,    4.2, 5.2, 0.0, 0.0, 0.0, 0.0, 0 },
        { "04_proposal.bmp", SCENE_PROPOSAL, 6.0, 7.0, 0.0, 1.0, 0.0, 0.0, 0 },
        { "05_yes.bmp",      SCENE_YES,      8.0, 9.0, 0.0, 1.0, 1.0, 1.0, 0 },
        { "06_maybe.bmp",    SCENE_MAYBE,    8.0, 9.0, 0.0, 1.0, 1.0, 0.0, 0 },
        { "07_ascii.bmp",    SCENE_PROPOSAL, 6.0, 7.0, 0.0, 1.0, 0.0, 0.0, 1 },
    };

    char path[MAX_PATH];
    for (int i = 0; i < (int)(sizeof(shots) / sizeof(shots[0])); i++) {
        app_init(&g_app);
        g_app.audio_available = 1;
        g_app.state = shots[i].st;
        g_app.bloom_t = shots[i].bloom_t;
        g_app.time = shots[i].t;
        g_app.gate_fade = shots[i].gate_f;
        g_app.proposal_fade = shots[i].prop_f;
        g_app.response_fade = shots[i].resp_f;
        g_app.joy_boost = shots[i].joy;
        g_app.ascii_mode = shots[i].ascii;
        garden_trigger_ripple(&g_app, 398.0, 272.0, 42.0);
        if (shots[i].st == SCENE_YES) {
            garden_spawn_burst(&g_app, 42, 1);
            garden_update(&g_app, 0.6);
        } else {
            garden_update(&g_app, 0.8);
        }
        render_to_dc(mem, w, h, &g_app);
        snprintf(path, sizeof(path), "%s/%s", outdir, shots[i].name);
        save_dc_bmp(hbmp, w, h, path);
        printf("Saved %s\n", path);
    }

    SelectObject(mem, old);
    DeleteObject(hbmp);
    DeleteDC(mem);
    return 0;
}

static void update_hover(int mx, int my) {
    g_mouse_x = mx;
    g_mouse_y = my;
    g_app.hover_yes    = pt_in_rect(mx, my, g_app.btn_yes);
    g_app.hover_maybe  = pt_in_rect(mx, my, g_app.btn_maybe);
    g_app.hover_replay = pt_in_rect(mx, my, g_app.btn_replay);
    g_app.hover_alt    = pt_in_rect(mx, my, g_app.btn_alt);
    g_app.hover_snd    = pt_in_rect(mx, my, g_app.btn_snd);
    g_app.hover_ascii  = 0;
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        g_win_w = LOWORD(lp);
        g_win_h = HIWORD(lp);
        if (g_win_h > 0) create_fonts(g_win_h);
        return 0;

    case WM_MOUSEMOVE:
        update_hover((int)(short)LOWORD(lp), (int)(short)HIWORD(lp));
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            int over_btn = g_app.hover_yes || g_app.hover_maybe || g_app.hover_replay ||
                           g_app.hover_alt || g_app.hover_snd ||
                           (g_app.state == SCENE_GATE);
            SetCursor(LoadCursor(NULL, over_btn ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;

    case WM_LBUTTONDOWN: {
        int mx = (int)(short)LOWORD(lp);
        int my = (int)(short)HIWORD(lp);
        update_hover(mx, my);

        if (g_app.audio_available && pt_in_rect(mx, my, g_app.btn_snd)) {
            audio_toggle_mute(&g_app);
            return 0;
        }
        if (g_app.state == SCENE_GATE) {
            app_open_gate(&g_app);
        } else if (mx < g_win_w / 4 && my < g_win_h / 3) {
            // click moon = sparkles idk

            garden_spawn_burst(&g_app, 18, 1);
        } else if (g_app.state == SCENE_PROPOSAL && g_app.proposal_fade > 0.35) {
            if (pt_in_rect(mx, my, g_app.btn_yes)) {
                app_choose_yes(&g_app);
            } else if (pt_in_rect(mx, my, g_app.btn_maybe)) {
                app_choose_maybe(&g_app);
            }
        } else if (g_app.state == SCENE_YES) {
            if (pt_in_rect(mx, my, g_app.btn_replay)) {
                app_replay(&g_app);
            } else {
                garden_spawn_burst(&g_app, 14, 1);
            }
        } else if (g_app.state == SCENE_MAYBE) {
            if (pt_in_rect(mx, my, g_app.btn_alt)) {
                app_choose_yes(&g_app);
            } else if (pt_in_rect(mx, my, g_app.btn_replay)) {
                app_replay(&g_app);
            }
        } else if (g_app.state == SCENE_BLOOM) {

            garden_trigger_ripple(&g_app, 398.0, 272.0, 50.0);
        }
        return 0;
    }

    case WM_KEYDOWN:
        switch (wp) {
        case VK_ESCAPE:
            PostQuitMessage(0);
            break;
        case VK_RETURN:
        case VK_SPACE:
            if (g_app.state == SCENE_GATE) app_open_gate(&g_app);
            else if (g_app.state == SCENE_BLOOM) g_app.bloom_t = 4.75;
            break;
        case 'R':
            if (g_app.state != SCENE_GATE) app_replay(&g_app);
            break;
        case 'M':
            audio_toggle_mute(&g_app);
            break;
        case 'H':

            garden_spawn_burst(&g_app, 20, 1);
            break;
        case 'Y':
            if (g_app.state == SCENE_PROPOSAL || g_app.state == SCENE_MAYBE)
                app_choose_yes(&g_app);
            break;
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int cw = rc.right - rc.left;
        int ch = rc.bottom - rc.top;
        if (cw > 0 && ch > 0) {
            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, cw, ch);
            HBITMAP old = (HBITMAP)SelectObject(mem, bmp);
            render_to_dc(mem, cw, ch, &g_app);
            BitBlt(hdc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// why is win32 like this
int main(int argc, char **argv) {
    if (!fb_init(&g_fb, FB_W, FB_H)) {
        fprintf(stderr, "Failed to allocate framebuffer.\n");
        return 1;
    }

    memset(&g_bmi, 0, sizeof(g_bmi));
    g_bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_bmi.bmiHeader.biWidth = FB_W;
    g_bmi.bmiHeader.biHeight = -FB_H;
    g_bmi.bmiHeader.biPlanes = 1;
    g_bmi.bmiHeader.biBitCount = 32;
    g_bmi.bmiHeader.biCompression = BI_RGB;

    if (argc >= 3 && strcmp(argv[1], "--dump-frames") == 0) {
        int rc = dump_frames_mode(argv[2]);
        fb_free(&g_fb);
        return rc;
    }

    app_init(&g_app);
    audio_init(&g_app);

    HINSTANCE hInst = GetModuleHandle(NULL);
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = L"BloomGardenClass";
    wc.hbrBackground = NULL;
    RegisterClassW(&wc);

    RECT wr = { 0, 0, WIN_DEFAULT_W, WIN_DEFAULT_H };
    DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&wr, style, FALSE);
    int ww = wr.right - wr.left;
    int wh = wr.bottom - wr.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    HWND hwnd = CreateWindowW(
        wc.lpszClassName,
        L"bloom",
        style,
        sx, sy, ww, wh,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) {
        audio_close();
        fb_free(&g_fb);
        return 1;
    }

    create_fonts(WIN_DEFAULT_H);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);

    MSG msg;
    int running = 1;
    while (running) {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = 0;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        QueryPerformanceCounter(&now);
        double dt = (double)(now.QuadPart - prev.QuadPart) / (double)freq.QuadPart;
        if (dt < 0.015) {
            Sleep(1);
            continue;
        }
        prev = now;

        app_update(&g_app, dt);
        InvalidateRect(hwnd, NULL, FALSE);
        UpdateWindow(hwnd);
    }

    audio_close();
    if (g_font_gate_title) DeleteObject(g_font_gate_title);
    if (g_font_gate_sub)   DeleteObject(g_font_gate_sub);
    if (g_font_proposal)   DeleteObject(g_font_proposal);
    if (g_font_sub)        DeleteObject(g_font_sub);
    if (g_font_btn)        DeleteObject(g_font_btn);
    if (g_font_chip)       DeleteObject(g_font_chip);
    fb_free(&g_fb);
    return 0;
}

