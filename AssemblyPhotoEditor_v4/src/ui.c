#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>

#include <SDL_syswm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "image.h"
#include "ui.h"


enum { INITIAL_W = 1240, INITIAL_H = 750, SIDE_W = 266, PAD = 24, PATH_CAP = 32768 };
enum { CHOOSE_OPEN, CHOOSE_SAVE, UNDO, REDO, TAB_FILTERS, TAB_EFFECTS, TAB_LOOKS, TAB_TRANSFORM, TAB_VIEW,
       FILTER_FIRST, FILTER_LAST = FILTER_FIRST + FILTER_COUNT - 1,
       TRANSFORM_FIRST, TRANSFORM_LAST = TRANSFORM_FIRST + TRANSFORM_COUNT - 1,
       EFFECT_FIRST, EFFECT_LAST = EFFECT_FIRST + EFFECT_COUNT - 1,
       PRESET_FIRST, PRESET_LAST = PRESET_FIRST + PRESET_COUNT - 1,
       ZOOM_OUT, ZOOM_FIT, ZOOM_IN, COMPARE, APPLY_FILTER, SELECT_AREA, CLEAR_AREA, CROP_AREA, RESET_IMAGE, CONTROL_COUNT };

typedef struct Editor {
    SDL_Window *window;
    SDL_Renderer *renderer;
    HWND owner;
    Image image;
    SDL_Texture *before;
    SDL_Texture *after;
    wchar_t source[PATH_CAP];
    wchar_t status[512];
    Filter filter;
    Effect effect;
    Preset preset;
    Transform transform;
    int filter_values[FILTER_COUNT];
    int transform_values[TRANSFORM_COUNT];
    int tab;
    int focus;
    int zoom;
    int wipe_percent;
    int pan_x;
    int pan_y;
    SDL_Point pointer;
    SDL_Point anchor;
    SDL_Rect draft;
    bool select_tool;
    bool dragging_area;
    Uint64 histogram[64];
    bool compare;
    bool keyboard;
    bool sliding;
    bool panning;
    bool wiping;
    bool hovering;
    bool running;
} Editor;

typedef struct Layout {
    int width, height;
    SDL_Rect buttons[CONTROL_COUNT];
    SDL_Rect slider;
    SDL_Rect original;
    SDL_Rect edited;
    SDL_Rect wipe;
} Layout;

static const SDL_Color bg = {17, 21, 22, 255};
static const SDL_Color panel = {25, 31, 32, 255};
static const SDL_Color canvas = {12, 16, 17, 255};
static const SDL_Color line = {52, 63, 64, 255};
static const SDL_Color ink = {233, 242, 239, 255};
static const SDL_Color muted = {159, 179, 176, 255};
static const SDL_Color accent = {143, 237, 199, 255};
static const SDL_Color deep = {20, 48, 41, 255};


static Layout layout_for(SDL_Window *window)
{
    Layout l = {0};
    SDL_GetWindowSize(window, &l.width, &l.height);
    l.buttons[UNDO] = (SDL_Rect){l.width - 417, 27, 76, 38};
    l.buttons[REDO] = (SDL_Rect){l.width - 331, 27, 80, 38};
    l.buttons[CHOOSE_OPEN] = (SDL_Rect){l.width - 238, 27, 97, 38};
    l.buttons[CHOOSE_SAVE] = (SDL_Rect){l.width - 131, 27, 107, 38};
    int left = PAD + 14;
    int width = SIDE_W - 28;
    l.buttons[TAB_FILTERS] = (SDL_Rect){left, 127, 76, 31};
    l.buttons[TAB_EFFECTS] = (SDL_Rect){left + 81, 127, 76, 31};
    l.buttons[TAB_LOOKS] = (SDL_Rect){left + 162, 127, 76, 31};
    l.buttons[TAB_TRANSFORM] = (SDL_Rect){left, 165, 115, 31};
    l.buttons[TAB_VIEW] = (SDL_Rect){left + 123, 165, 115, 31};
    int col = (width - 8) / 2;
    for (int i = 0; i < FILTER_COUNT; ++i) {
        l.buttons[FILTER_FIRST + i] = (SDL_Rect){left + i % 2 * (col + 8), 211 + i / 2 * 37, col, 31};
    }
    for (int i = 0; i < TRANSFORM_COUNT; ++i) {
        l.buttons[TRANSFORM_FIRST + i] = (SDL_Rect){left + i % 2 * (col + 8), 211 + i / 2 * 37, col, 31};
    }
    for (int i = 0; i < EFFECT_COUNT; ++i) {
        l.buttons[EFFECT_FIRST + i] = (SDL_Rect){left, 211 + i * 31, width, 27};
    }
    for (int i = 0; i < PRESET_COUNT; ++i) {
        l.buttons[PRESET_FIRST + i] = (SDL_Rect){left, 211 + i * 41, width, 34};
    }
    l.buttons[ZOOM_OUT] = (SDL_Rect){left, 211, 69, 34};
    l.buttons[ZOOM_FIT] = (SDL_Rect){left + 78, 211, 82, 34};
    l.buttons[ZOOM_IN] = (SDL_Rect){left + 169, 211, 69, 34};
    l.buttons[COMPARE] = (SDL_Rect){left, 284, width, 36};
    l.slider = (SDL_Rect){PAD + 23, 411, SIDE_W - 46, 31};
    l.buttons[APPLY_FILTER] = (SDL_Rect){left, 464, width, 39};
    l.buttons[SELECT_AREA] = (SDL_Rect){left, 511, 104, 32};
    l.buttons[CLEAR_AREA] = (SDL_Rect){left + 112, 511, width - 112, 32};
    l.buttons[CROP_AREA] = (SDL_Rect){left, 550, 126, 32};
    l.buttons[RESET_IMAGE] = (SDL_Rect){left + 134, 550, width - 134, 32};
    left = PAD + SIDE_W + 17;
    int available = l.width - left - PAD - 14;
    l.original = (SDL_Rect){left, 111, available / 2, l.height - 190};
    l.edited = (SDL_Rect){left + l.original.w + 14, 111, available - l.original.w, l.original.h};
    l.wipe = (SDL_Rect){left, 111, available + 14, l.original.h};
    return l;
}

static void fill(SDL_Renderer *r, SDL_Rect rect, SDL_Color color)
{
    SDL_SetRenderDrawColor(r, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(r, &rect);
}

static void outline(SDL_Renderer *r, SDL_Rect rect, SDL_Color color)
{
    SDL_SetRenderDrawColor(r, color.r, color.g, color.b, color.a);
    SDL_RenderDrawRect(r, &rect);
}

static void label(SDL_Renderer *r, SDL_Rect area, const wchar_t *text,
                  int px, int weight, SDL_Color color, bool centered)
{
    if (!text[0] || area.w <= 0 || area.h <= 0) {
        return;
    }
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) {
        return;
    }
    HFONT font = CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = area.w;
    info.bmiHeader.biHeight = -area.h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    Uint32 *pixels = NULL;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, NULL, 0);
    if (bitmap && font) {
        HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
        HGDIOBJ old_font = SelectObject(dc, font);
        size_t count = (size_t)area.w * area.h;
        memset(pixels, 0, count * sizeof(*pixels));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT rect = {0, 0, area.w, area.h};
        DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX |
                  DT_END_ELLIPSIS | (centered ? DT_CENTER : DT_LEFT));
        GdiFlush();
        Uint32 rgb = (Uint32)color.r << 16 | (Uint32)color.g << 8 | color.b;
        for (size_t i = 0; i < count; ++i) {
            pixels[i] = ((pixels[i] & 255u) << 24) | rgb;
        }
        SDL_Texture *texture = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888,
                                                 SDL_TEXTUREACCESS_STATIC, area.w, area.h);
        if (texture) {
            SDL_UpdateTexture(texture, NULL, pixels, area.w * 4);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            SDL_RenderCopy(r, texture, NULL, &area);
            SDL_DestroyTexture(texture);
        }
        SelectObject(dc, old_font);
        SelectObject(dc, old_bitmap);
    }
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(dc);
}


static const wchar_t *filter_name(Filter filter)
{
    static const wchar_t *names[] = {
        L"Grayscale", L"Invert", L"Brightness", L"Contrast", L"Sepia",
        L"Threshold", L"Saturation", L"Posterize"
    };
    return names[filter];
}

static const wchar_t *transform_name(Transform transform)
{
    static const wchar_t *names[] = {
        L"Rotate left", L"Rotate right", L"Flip horizontal",
        L"Flip vertical", L"Center crop", L"Resize"
    };
    return names[transform];
}

static const wchar_t *effect_name(Effect effect)
{
    static const wchar_t *names[] = {L"Blur", L"Sharpen", L"Edge detection", L"Emboss", L"Auto contrast"};
    return names[effect];
}

static const wchar_t *preset_name(Preset preset)
{
    static const wchar_t *names[] = {L"Vintage", L"Monochrome", L"Vivid"};
    return names[preset];
}

static bool visible(const Editor *e, int control)
{
    if (control >= FILTER_FIRST && control <= FILTER_LAST) {
        return e->tab == TAB_FILTERS;
    }
    if (control >= TRANSFORM_FIRST && control <= TRANSFORM_LAST) {
        return e->tab == TAB_TRANSFORM;
    }
    if (control >= EFFECT_FIRST && control <= EFFECT_LAST) {
        return e->tab == TAB_EFFECTS;
    }
    if (control >= PRESET_FIRST && control <= PRESET_LAST) {
        return e->tab == TAB_LOOKS;
    }
    if (control >= ZOOM_OUT && control <= COMPARE) {
        return e->tab == TAB_VIEW;
    }
    if (control == APPLY_FILTER) {
        return e->tab != TAB_VIEW;
    }
    return true;
}

static bool enabled(const Editor *e, int control)
{
    if (!visible(e, control)) {
        return false;
    }
    switch (control) {
    case CHOOSE_OPEN:
    case TAB_FILTERS:
    case TAB_TRANSFORM:
    case TAB_VIEW:
    case TAB_EFFECTS:
    case TAB_LOOKS:
        return true;
    case UNDO:
        return image_can_undo(&e->image);
    case REDO:
        return image_can_redo(&e->image);
    case CLEAR_AREA:
        return e->select_tool || image_selection(&e->image).w;
    case CROP_AREA:
        return image_selection(&e->image).w > 0;
    case RESET_IMAGE:
        return e->image.edits > 0;
    default:
        return e->image.working != NULL;
    }
}

static void button(Editor *e, const Layout *l, int control, const wchar_t *name, bool primary)
{
    SDL_Rect rect = l->buttons[control];
    bool usable = enabled(e, control);
    bool chosen =
        (e->tab == control) ||
        (e->tab == TAB_FILTERS && control == FILTER_FIRST + (int)e->filter) ||
        (e->tab == TAB_TRANSFORM && control == TRANSFORM_FIRST + (int)e->transform) ||
        (e->tab == TAB_EFFECTS && control == EFFECT_FIRST + (int)e->effect) ||
        (e->tab == TAB_LOOKS && control == PRESET_FIRST + (int)e->preset) ||
        (control == COMPARE && e->compare) || (control == SELECT_AREA && e->select_tool);
    SDL_Color color = primary && usable ? accent : chosen && usable ? deep : panel;
    fill(e->renderer, rect, color);
    outline(e->renderer, rect, chosen && usable ? accent : line);
    if (e->keyboard && e->focus == control && usable) {
        outline(e->renderer, (SDL_Rect){rect.x - 2, rect.y - 2, rect.w + 4, rect.h + 4}, accent);
    }
    label(e->renderer, (SDL_Rect){rect.x + 4, rect.y, rect.w - 8, rect.h},
          name, control >= TAB_FILTERS && control <= TRANSFORM_LAST ? 14 : 15,
          FW_SEMIBOLD, !usable ? muted : primary ? bg : ink, true);
}

static SDL_Rect well_for(SDL_Rect panel_rect)
{
    return (SDL_Rect){panel_rect.x + 9, panel_rect.y + 44, panel_rect.w - 18, panel_rect.h - 53};
}

static SDL_Rect image_fit(const Editor *e, SDL_Rect frame, int w, int h)
{
    SDL_Rect fit = frame;
    if ((long long)frame.w * h > (long long)frame.h * w) {
        fit.w = SDL_max(1, (int)((long long)frame.h * w / h));
    } else {
        fit.h = SDL_max(1, (int)((long long)frame.w * h / w));
    }
    fit.w = SDL_max(1, fit.w * e->zoom / 100);
    fit.h = SDL_max(1, fit.h * e->zoom / 100);
    fit.x += (frame.w - fit.w) / 2 + e->pan_x;
    fit.y += (frame.h - fit.h) / 2 + e->pan_y;
    return fit;
}

static void render_pixels(Editor *e, SDL_Rect well, SDL_Rect clip, SDL_Texture *texture, SDL_Surface *surface)
{
    if (texture && clip.w > 0 && clip.h > 0) {
        SDL_Rect fit = image_fit(e, well, surface->w, surface->h);
        SDL_RenderSetClipRect(e->renderer, &clip);
        SDL_RenderCopy(e->renderer, texture, NULL, &fit);
        SDL_RenderSetClipRect(e->renderer, NULL);
    }
}

static void preview_frame(Editor *e, SDL_Rect box, const wchar_t *title, const SDL_Surface *surface)
{
    fill(e->renderer, box, panel);
    outline(e->renderer, box, line);
    label(e->renderer, (SDL_Rect){box.x + 14, box.y + 6, box.w - 100, 31},
          title, 17, FW_SEMIBOLD, ink, false);
    if (surface) {
        wchar_t dimensions[55];
        swprintf(dimensions, 55, L"%d x %d", surface->w, surface->h);
        label(e->renderer, (SDL_Rect){box.x + box.w - 101, box.y + 6, 96, 31},
              dimensions, 13, FW_NORMAL, muted, true);
    }
    SDL_Rect well = well_for(box);
    fill(e->renderer, well, canvas);
    if (!surface) {
        label(e->renderer, (SDL_Rect){well.x + 12, well.y + well.h / 2 - 14, well.w - 24, 28},
              L"Open or drop a BMP", 15, FW_NORMAL, muted, true);
    }
}

static void draw_selection(Editor *e, SDL_Rect well, SDL_Rect clip)
{
    SDL_Rect rect = e->dragging_area ? e->draft : image_selection(&e->image);
    if (!rect.w || !clip.w) {
        return;
    }
    SDL_Surface *s = e->image.working;
    SDL_Rect fit = image_fit(e, well, s->w, s->h);
    int x = (int)((Sint64)rect.x * fit.w / s->w);
    int y = (int)((Sint64)rect.y * fit.h / s->h);
    int right = (int)(((Sint64)(rect.x + rect.w) * fit.w + s->w - 1) / s->w);
    int bottom = (int)(((Sint64)(rect.y + rect.h) * fit.h + s->h - 1) / s->h);
    SDL_Rect box = {fit.x + x, fit.y + y, right - x, bottom - y};
    SDL_RenderSetClipRect(e->renderer, &clip);
    outline(e->renderer, (SDL_Rect){box.x - 1, box.y - 1, box.w + 2, box.h + 2}, bg);
    outline(e->renderer, box, accent);
    SDL_RenderSetClipRect(e->renderer, NULL);
}

static void draw_previews(Editor *e, const Layout *l)
{
    if (e->compare && e->image.working) {
        preview_frame(e, l->wipe, L"Original / Edited   (drag the divider)", e->image.working);
        SDL_Rect well = well_for(l->wipe);
        int left = well.w * e->wipe_percent / 100;
        SDL_Rect before = {well.x, well.y, left, well.h};
        SDL_Rect after = {well.x + left, well.y, well.w - left, well.h};
        render_pixels(e, well, before, e->before, e->image.original);
        render_pixels(e, well, after, e->after, e->image.working);
        draw_selection(e, well, after);
        fill(e->renderer, (SDL_Rect){well.x + left - 1, well.y, 2, well.h}, accent);
        fill(e->renderer, (SDL_Rect){well.x + left - 6, well.y + well.h / 2 - 15, 12, 30}, accent);
        return;
    }
    wchar_t edited[64];
    swprintf(edited, 64, L"Edited  (%u %ls)", e->image.edits, e->image.edits == 1 ? L"edit" : L"edits");
    preview_frame(e, l->original, L"Original", e->image.original);
    preview_frame(e, l->edited, edited, e->image.working);
    SDL_Rect before = well_for(l->original);
    SDL_Rect after = well_for(l->edited);
    render_pixels(e, before, before, e->before, e->image.original);
    render_pixels(e, after, after, e->after, e->image.working);
    draw_selection(e, after, after);
}

static void inspect_pixel(Editor *e, const Layout *l)
{
    if (!e->hovering || !e->image.working) {
        return;
    }
    SDL_Rect before = well_for(e->compare ? l->wipe : l->original);
    SDL_Rect after = well_for(e->compare ? l->wipe : l->edited);
    bool original = SDL_PointInRect(&e->pointer, &before) &&
                    (!e->compare || e->pointer.x < before.x + before.w * e->wipe_percent / 100);
    SDL_Rect well = original ? before : after;
    SDL_Surface *surface = original ? e->image.original : e->image.working;
    SDL_Rect fit = image_fit(e, well, surface->w, surface->h);
    if (!SDL_PointInRect(&e->pointer, &well) || !SDL_PointInRect(&e->pointer, &fit)) {
        return;
    }
    int x = (int)((Sint64)(e->pointer.x - fit.x) * surface->w / fit.w);
    int y = (int)((Sint64)(e->pointer.y - fit.y) * surface->h / fit.h);
    const Uint8 *pixel = (const Uint8 *)surface->pixels + (size_t)y * surface->pitch + (size_t)x * 3;
    wchar_t info[100];
    swprintf(info, 100, L"%ls (%d, %d)   RGB %u / %u / %u", original ? L"Original" : L"Edited",
             x, y, (unsigned)pixel[0], (unsigned)pixel[1], (unsigned)pixel[2]);
    label(e->renderer, (SDL_Rect){l->width - 371, l->height - 29, 346, 21},
          info, 13, FW_SEMIBOLD, accent, true);
}

static int setting(const Editor *e)
{
    return e->tab == TAB_TRANSFORM ? e->transform_values[e->transform] : e->filter_values[e->filter];
}

static Setting setting_limits(const Editor *e)
{
    return e->tab == TAB_TRANSFORM ? transform_setting(e->transform) : filter_setting(e->filter);
}

static bool adjustable(const Editor *e)
{
    return (e->tab == TAB_FILTERS || e->tab == TAB_TRANSFORM) && setting_limits(e).step != 0;
}

static void draw_histogram(Editor *e)
{
    const int x = PAD + 14, y = 346, width = SIDE_W - 28, height = 90;
    label(e->renderer, (SDL_Rect){x, y - 31, width, 24}, L"Edited intensity histogram",
          14, FW_SEMIBOLD, ink, false);
    fill(e->renderer, (SDL_Rect){x, y, width, height}, canvas);
    Uint64 peak = 0;
    for (int i = 0; i < 64; ++i) {
        peak = SDL_max(peak, e->histogram[i]);
    }
    for (int i = 0; peak && i < 64; ++i) {
        int bar = (int)(e->histogram[i] * (height - 4) / peak);
        fill(e->renderer, (SDL_Rect){x + i * width / 64, y + height - bar,
             x + (i + 1) * width / 64 - (x + i * width / 64) - 1, bar}, accent);
    }
    label(e->renderer, (SDL_Rect){x, y + height + 2, width, 22}, L"0 (dark)                           255 (light)",
          13, FW_NORMAL, muted, false);
}

static void draw_adjustment(Editor *e, const Layout *l)
{
    if (!adjustable(e)) {
        static const wchar_t *descriptions[] = {
            L"Average the RGB channels", L"Invert each RGB channel", L"", L"",
            L"Apply a warm sepia matrix", L"", L"", L""
        };
        const wchar_t *description = e->tab == TAB_TRANSFORM
                                   ? L"Changes the working image only"
                                   : e->tab == TAB_EFFECTS ? L"Uses the active area"
                                   : e->tab == TAB_LOOKS ? L"One look, one undo step" : descriptions[e->filter];
        label(e->renderer, (SDL_Rect){PAD + 14, 381, SIDE_W - 28, 28},
              description, 14, FW_NORMAL, muted, false);
        return;
    }
    wchar_t amount[56];
    const Setting range = setting_limits(e);
    const wchar_t *format;
    if (e->tab == TAB_TRANSFORM) {
        format = e->transform == CENTER_CROP ? L"Keep %d%% from center" : L"Size %d%%";
    } else {
        format = e->filter == FILTER_BRIGHTNESS ? L"%+d levels" :
                 e->filter == FILTER_THRESHOLD ? L"Cutoff %d" :
                 e->filter == FILTER_POSTERIZE ? L"%d bits per channel" : L"%d%%";
    }
    swprintf(amount, 56, format, setting(e));
    label(e->renderer, (SDL_Rect){PAD + 14, 381, SIDE_W - 28, 27}, amount, 16, FW_SEMIBOLD, ink, false);
    SDL_Rect track = {l->slider.x, l->slider.y + 13, l->slider.w, 4};
    fill(e->renderer, track, line);
    int x = track.x + (track.w - 1) * (setting(e) - range.min) / (range.max - range.min);
    fill(e->renderer, (SDL_Rect){x - 5, track.y - 4, 11, 12}, accent);
    if (e->keyboard && e->focus == APPLY_FILTER) {
        label(e->renderer, (SDL_Rect){PAD + 14, 438, SIDE_W - 28, 19},
              L"Left / Right to adjust", 13, FW_NORMAL, muted, false);
    }
}

static void draw(Editor *e)
{
    Layout l = layout_for(e->window);
    SDL_Renderer *r = e->renderer;
    fill(r, (SDL_Rect){0, 0, l.width, l.height}, bg);
    fill(r, (SDL_Rect){PAD, 30, 5, 33}, accent);
    label(r, (SDL_Rect){PAD + 16, 15, l.width - 480, 49},
          L"Assembly Photo Editor", 30, FW_SEMIBOLD, ink, false);
    label(r, (SDL_Rect){PAD + 17, 59, l.width - 480, 23},
          L"v4  /  BMP editor  /  x86-64 NASM", 14, FW_NORMAL, muted, false);
    fill(r, (SDL_Rect){PAD, 95, l.width - PAD * 2, 1}, line);
    SDL_Rect side = {PAD, 111, SIDE_W, l.height - 190};
    fill(r, side, panel);
    outline(r, side, line);

    button(e, &l, CHOOSE_OPEN, L"Open BMP", false);
    button(e, &l, CHOOSE_SAVE, L"Save BMP", true);
    button(e, &l, UNDO, L"Undo", false);
    button(e, &l, REDO, L"Redo", false);
    button(e, &l, TAB_FILTERS, L"Filters", false);
    button(e, &l, TAB_TRANSFORM, L"Transform", false);
    button(e, &l, TAB_VIEW, L"View", false);
    button(e, &l, TAB_EFFECTS, L"Effects", false);
    button(e, &l, TAB_LOOKS, L"Looks", false);

    if (e->tab == TAB_VIEW) {
        button(e, &l, ZOOM_OUT, L"−", false);
        button(e, &l, ZOOM_FIT, L"Fit", false);
        button(e, &l, ZOOM_IN, L"+", false);
        wchar_t zoom[44];
        swprintf(zoom, 44, L"%d%% of fit", e->zoom);
        label(r, (SDL_Rect){PAD + 14, 247, SIDE_W - 28, 24}, zoom, 14, FW_NORMAL, muted, true);
        button(e, &l, COMPARE, e->compare ? L"Side-by-side view" : L"Comparison wipe", false);
        draw_histogram(e);
    } else {
        if (e->tab == TAB_FILTERS) {
            for (int i = 0; i < FILTER_COUNT; ++i) {
                button(e, &l, FILTER_FIRST + i, filter_name((Filter)i), false);
            }
        } else if (e->tab == TAB_EFFECTS) {
            for (int i = 0; i < EFFECT_COUNT; ++i) {
                button(e, &l, EFFECT_FIRST + i, effect_name((Effect)i), false);
            }
        } else if (e->tab == TAB_LOOKS) {
            for (int i = 0; i < PRESET_COUNT; ++i) {
                button(e, &l, PRESET_FIRST + i, preset_name((Preset)i), false);
            }
        } else {
            for (int i = 0; i < TRANSFORM_COUNT; ++i) {
                button(e, &l, TRANSFORM_FIRST + i, transform_name((Transform)i), false);
            }
        }
        fill(r, (SDL_Rect){PAD + 14, 367, SIDE_W - 28, 1}, line);
        draw_adjustment(e, &l);
        button(e, &l, APPLY_FILTER, e->tab == TAB_TRANSFORM ? L"Apply transform" : e->tab == TAB_EFFECTS ? L"Apply effect" : e->tab == TAB_LOOKS ? L"Apply look" : image_selection(&e->image).w ? L"Filter selected area" : L"Apply filter", true);
    }
    button(e, &l, SELECT_AREA, L"Select area", false);
    button(e, &l, CLEAR_AREA, L"Clear selection", false);
    button(e, &l, CROP_AREA, L"Crop selection", false);
    button(e, &l, RESET_IMAGE, L"Reset edits", false);
    draw_previews(e, &l);
    fill(r, (SDL_Rect){PAD, l.height - 62, l.width - PAD * 2, 1}, line);
    label(r, (SDL_Rect){PAD, l.height - 56, l.width - PAD * 2, 25},
          e->status, 14, FW_SEMIBOLD, ink, false);
    label(r, (SDL_Rect){PAD, l.height - 29, l.width - 398, 21},
          L"Ctrl+O Open    Ctrl+S Save    Ctrl+Z Undo    Ctrl+Y Redo    Scroll to zoom",
          13, FW_NORMAL, muted, false);
    inspect_pixel(e, &l);
}

static void status(Editor *e, const wchar_t *message)
{
    swprintf(e->status, 512, L"%ls", message);
}

static void sdl_error(Editor *e, const wchar_t *action)
{
    wchar_t detail[355] = L"Unknown SDL error";
    MultiByteToWideChar(CP_UTF8, 0, SDL_GetError(), -1, detail, 355);
    swprintf(e->status, 512, L"%ls. %ls", action, detail);
}

static char *utf8(const wchar_t *path)
{
    int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, NULL, 0, NULL, NULL);
    char *text = count > 0 ? SDL_malloc((size_t)count) : NULL;
    if (!text) {
        SDL_SetError("Could not convert the file path");
        return NULL;
    }
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, text, count, NULL, NULL);
    return text;
}

static const wchar_t *file_name(const wchar_t *path)
{
    const wchar_t *slash = wcsrchr(path, L'\\');
    const wchar_t *forward = wcsrchr(path, L'/');
    if (forward && (!slash || forward > slash)) {
        slash = forward;
    }
    return slash ? slash + 1 : path;
}


static void refresh_histogram(Editor *e)
{
    memset(e->histogram, 0, sizeof(e->histogram));
    SDL_Surface *image = e->image.working;
    if (!image || SDL_LockSurface(image) < 0) {
        return;
    }
    for (int y = 0; y < image->h; ++y) {
        const Uint8 *row = (const Uint8 *)image->pixels + (size_t)y * image->pitch;
        for (int x = 0; x < image->w; ++x, row += 3) {
            unsigned mean = ((unsigned)row[0] + row[1] + row[2]) / 3;
            ++e->histogram[mean / 4];
        }
    }
    SDL_UnlockSurface(image);
}

static void fit_view(Editor *e)
{
    e->zoom = 100;
    e->pan_x = 0;
    e->pan_y = 0;
}

static void reset_settings(Editor *e)
{
    for (int i = 0; i < FILTER_COUNT; ++i) {
        e->filter_values[i] = filter_setting((Filter)i).initial;
    }
    for (int i = 0; i < TRANSFORM_COUNT; ++i) {
        e->transform_values[i] = transform_setting((Transform)i).initial;
    }
}

static bool load(Editor *e, const wchar_t *path)
{
    Image next = {0};
    char *name = utf8(path);
    bool loaded = name && image_load(&next, name);
    SDL_free(name);
    if (!loaded) {
        sdl_error(e, L"Could not open BMP");
        return false;
    }
    SDL_Texture *before = SDL_CreateTextureFromSurface(e->renderer, next.original);
    SDL_Texture *after = SDL_CreateTextureFromSurface(e->renderer, next.working);
    if (!before || !after) {
        sdl_error(e, L"Could not create image previews");
        SDL_DestroyTexture(before);
        SDL_DestroyTexture(after);
        image_clear(&next);
        return false;
    }
    SDL_DestroyTexture(e->before);
    SDL_DestroyTexture(e->after);
    image_clear(&e->image);
    e->before = before;
    e->after = after;
    e->image = next;
    e->select_tool = e->dragging_area = false;
    fit_view(e);
    reset_settings(e);
    refresh_histogram(e);
    swprintf(e->source, PATH_CAP, L"%ls", path);
    swprintf(e->status, 512, L"Opened %.360ls  (%d x %d)", file_name(path),
             next.original->w, next.original->h);
    return true;
}

static bool update_preview(Editor *e)
{
    SDL_Texture *after = SDL_CreateTextureFromSurface(e->renderer, e->image.working);
    if (!after) {
        sdl_error(e, L"Could not update preview. You can undo the edit or export the image.");
        return false;
    }
    SDL_DestroyTexture(e->after);
    e->after = after;
    refresh_histogram(e);
    return true;
}

static bool apply(Editor *e)
{
    bool transform = e->tab == TAB_TRANSFORM;
    const wchar_t *name = transform ? transform_name(e->transform)
                       : e->tab == TAB_EFFECTS ? effect_name(e->effect)
                       : e->tab == TAB_LOOKS ? preset_name(e->preset) : filter_name(e->filter);
    bool ok = e->tab == TAB_EFFECTS ? image_effect(&e->image, e->effect)
            : e->tab == TAB_LOOKS ? image_preset(&e->image, e->preset)
            : transform ? image_transform(&e->image, e->transform, setting(e))
                        : image_apply(&e->image, e->filter, setting(e));
    if (!ok) {
        sdl_error(e, transform ? L"Could not apply transform" : L"Could not apply filter");
        return false;
    }
    if (!update_preview(e)) {
        return false;
    }
    swprintf(e->status, 512, L"Applied %ls  (%d x %d)",
             name,
             e->image.working->w, e->image.working->h);
    return true;
}

static bool file_identity(const wchar_t *path, BY_HANDLE_FILE_INFORMATION *info)
{
    HANDLE file = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    bool ok = GetFileInformationByHandle(file, info) != 0;
    CloseHandle(file);
    return ok;
}

static bool is_original(const Editor *e, const wchar_t *path)
{
    BY_HANDLE_FILE_INFORMATION a, b;
    return CompareStringOrdinal(e->source, -1, path, -1, TRUE) == CSTR_EQUAL ||
           (file_identity(e->source, &a) && file_identity(path, &b) &&
            a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
            a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow);
}

static bool save(Editor *e, const wchar_t *path)
{
    if (is_original(e, path)) {
        status(e, L"Choose a different file name to keep the original BMP.");
        return false;
    }
    wchar_t directory[PATH_CAP];
    wchar_t *name = NULL;
    DWORD full = GetFullPathNameW(path, PATH_CAP, directory, &name);
    if (!full || full >= PATH_CAP || !name) {
        status(e, L"Could not find the destination folder.");
        return false;
    }
    *name = L'\0';

    // Write beside the destination, then replace it only after SDL finishes.
    wchar_t temporary[MAX_PATH];
    if (!GetTempFileNameW(directory, L"ape", 0, temporary)) {
        swprintf(e->status, 512, L"Could not create a temporary BMP (Windows error %lu).", GetLastError());
        return false;
    }
    char *encoded = utf8(temporary);
    bool saved = encoded && image_save(&e->image, encoded);
    SDL_free(encoded);
    if (!saved) {
        sdl_error(e, L"Could not write BMP");
    } else if (!MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        swprintf(e->status, 512, L"Could not replace the destination (Windows error %lu).", GetLastError());
        saved = false;
    }
    if (!saved) {
        DeleteFileW(temporary);
        return false;
    }
    image_mark_saved(&e->image);
    swprintf(e->status, 512, L"Saved %.425ls", file_name(path));
    return true;
}

static bool discard(Editor *e)
{
    return !image_is_dirty(&e->image) || MessageBoxW(e->owner, L"Discard unsaved edits?",
           L"Assembly Photo Editor", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

static void file_dialog(Editor *e, bool writing)
{
    wchar_t path[PATH_CAP] = L"";
    if (writing) {
        wcscpy(path, L"edited.bmp");
    }
    OPENFILENAMEW dialog = {0};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = e->owner;
    dialog.lpstrFilter = L"Bitmap images (*.bmp)\0*.bmp\0\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = PATH_CAP;
    dialog.lpstrDefExt = L"bmp";
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                   (writing ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    BOOL selected = writing ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    if (!selected) {
        DWORD error = CommDlgExtendedError();
        if (error) {
            swprintf(e->status, 512, L"The file picker could not open (Windows error %lu).", error);
        }
        return;
    }
    if (writing) {
        save(e, path);
    } else if (discard(e)) {
        load(e, path);
    }
}


static void zoom_by(Editor *e, int delta)
{
    e->zoom = SDL_clamp(e->zoom + delta, 50, 300);
    if (e->zoom <= 100) {
        e->pan_x = 0;
        e->pan_y = 0;
    }
}

static void activate(Editor *e, int control)
{
    if (!enabled(e, control)) {
        return;
    }
    bool was_selecting = e->select_tool;
    e->select_tool = e->dragging_area = false;
    switch (control) {
    case SELECT_AREA:
        e->select_tool = !was_selecting;
        if (e->select_tool) {
            e->compare = false;
            status(e, L"Drag on the edited image to select an area. Esc cancels.");
        } else {
            status(e, L"Selection tool closed.");
        }
        break;
    case CLEAR_AREA:
        image_deselect(&e->image);
        status(e, L"Selection cleared. Filters apply to the whole image.");
        break;
    case CROP_AREA:
        if (!image_crop_selection(&e->image)) {
            sdl_error(e, L"Could not crop selection");
        } else if (update_preview(e)) {
            fit_view(e);
            status(e, L"Cropped to the selection. Undo restores the image and its selection.");
        }
        break;
    case CHOOSE_OPEN:
    case CHOOSE_SAVE:
        file_dialog(e, control == CHOOSE_SAVE);
        break;
    case TAB_FILTERS:
    case TAB_TRANSFORM:
    case TAB_VIEW:
    case TAB_EFFECTS:
    case TAB_LOOKS:
        e->tab = control;
        break;
    case APPLY_FILTER:
        apply(e);
        break;
    case UNDO:
    case REDO: {
        bool changed = control == UNDO ? image_undo(&e->image) : image_redo(&e->image);
        if (changed && update_preview(e)) {
            status(e, control == UNDO ? L"Undid one edit." : L"Redid one edit.");
        }
        break;
    }
    case RESET_IMAGE:
        if (!image_reset(&e->image)) {
            sdl_error(e, L"Could not reset image");
        } else if (update_preview(e)) {
            status(e, L"Restored original pixels. Undo can recover the previous edit.");
        }
        break;
    case ZOOM_IN:
    case ZOOM_OUT:
        zoom_by(e, control == ZOOM_IN ? 25 : -25);
        break;
    case ZOOM_FIT:
        fit_view(e);
        break;
    case COMPARE:
        e->compare = !e->compare;
        break;
    default:
        if (control >= FILTER_FIRST && control <= FILTER_LAST) {
            e->filter = (Filter)(control - FILTER_FIRST);
        } else if (control >= EFFECT_FIRST && control <= EFFECT_LAST) {
            e->effect = (Effect)(control - EFFECT_FIRST);
        } else if (control >= PRESET_FIRST && control <= PRESET_LAST) {
            e->preset = (Preset)(control - PRESET_FIRST);
        } else if (control >= TRANSFORM_FIRST && control <= TRANSFORM_LAST) {
            e->transform = (Transform)(control - TRANSFORM_FIRST);
        }
        break;
    }
}

static void adjust(Editor *e, int value)
{
    Setting limits = setting_limits(e);
    int next = SDL_clamp(value, limits.min, limits.max);
    if (e->tab == TAB_TRANSFORM) {
        e->transform_values[e->transform] = next;
    } else {
        e->filter_values[e->filter] = next;
    }
}

static void slide_to(Editor *e, SDL_Rect slider, int x)
{
    Setting limits = setting_limits(e);
    int offset = SDL_clamp(x - slider.x, 0, slider.w - 1);
    adjust(e, limits.min + (offset * (limits.max - limits.min) + (slider.w - 1) / 2) / (slider.w - 1));
}

static void key(Editor *e, const SDL_KeyboardEvent *key)
{
    SDL_Keycode sym = key->keysym.sym;
    Uint16 mod = key->keysym.mod;
    e->keyboard = true;
    if ((mod & KMOD_CTRL) && !key->repeat) {
        switch (sym) {
        case SDLK_o: activate(e, CHOOSE_OPEN); return;
        case SDLK_s: activate(e, CHOOSE_SAVE); return;
        case SDLK_z: activate(e, (mod & KMOD_SHIFT) ? REDO : UNDO); return;
        case SDLK_y: activate(e, REDO); return;
        case SDLK_0: fit_view(e); return;
        default: break;
        }
    }
    if (sym == SDLK_ESCAPE && e->select_tool) {
        e->select_tool = e->dragging_area = false;
        status(e, L"Selection cancelled.");
        return;
    }
    if (sym == SDLK_TAB && !key->repeat) {
        int step = mod & KMOD_SHIFT ? -1 : 1;
        do {
            e->focus = (e->focus + CONTROL_COUNT + step) % CONTROL_COUNT;
        } while (!enabled(e, e->focus));
    } else if ((sym == SDLK_RETURN || sym == SDLK_SPACE) && !key->repeat) {
        activate(e, e->focus);
    } else if (e->image.working && adjustable(e) && (sym == SDLK_LEFT || sym == SDLK_RIGHT)) {
        int step = setting_limits(e).step;
        adjust(e, setting(e) + (sym == SDLK_LEFT ? -step : step));
    } else if (e->image.working && (sym == SDLK_EQUALS || sym == SDLK_MINUS)) {
        zoom_by(e, sym == SDLK_EQUALS ? 25 : -25);
    }
}

static bool over_preview(const Editor *e, const Layout *l, SDL_Point point)
{
    SDL_Rect original = well_for(e->compare ? l->wipe : l->original);
    SDL_Rect edited = well_for(l->edited);
    return e->image.working && (SDL_PointInRect(&point, &original) ||
           (!e->compare && SDL_PointInRect(&point, &edited)));
}

static void wipe_to(Editor *e, const Layout *l, int x)
{
    SDL_Rect well = well_for(l->wipe);
    e->wipe_percent = SDL_clamp((x - well.x) * 100 / well.w, 2, 98);
}

static SDL_Point selection_pixel(SDL_Point p, SDL_Rect fit, const SDL_Surface *s)
{
    int x = SDL_clamp(p.x - fit.x, 0, fit.w - 1);
    int y = SDL_clamp(p.y - fit.y, 0, fit.h - 1);
    return (SDL_Point){
        x == fit.w - 1 ? s->w - 1 : (int)((Sint64)x * s->w / fit.w),
        y == fit.h - 1 ? s->h - 1 : (int)((Sint64)y * s->h / fit.h)
    };
}

static void update_draft(Editor *e, const Layout *l, SDL_Point point)
{
    SDL_Surface *s = e->image.working;
    SDL_Rect well = well_for(l->edited);
    SDL_Rect fit = image_fit(e, well, s->w, s->h);
    point.x = SDL_clamp(point.x, well.x, well.x + well.w - 1);
    point.y = SDL_clamp(point.y, well.y, well.y + well.h - 1);
    SDL_Point end = selection_pixel(point, fit, s);
    e->draft = (SDL_Rect){SDL_min(e->anchor.x, end.x), SDL_min(e->anchor.y, end.y),
                          abs(e->anchor.x - end.x) + 1, abs(e->anchor.y - end.y) + 1};
}

static void pointer_down(Editor *e, const Layout *l, const SDL_MouseButtonEvent *event)
{
    SDL_Point point = {event->x, event->y};
    if (e->select_tool && event->button == SDL_BUTTON_LEFT && over_preview(e, l, point)) {
        SDL_Surface *s = e->image.working;
        SDL_Rect well = well_for(l->edited);
        SDL_Rect fit = image_fit(e, well, s->w, s->h);
        if (SDL_PointInRect(&point, &well) && SDL_PointInRect(&point, &fit)) {
            e->dragging_area = true;
            e->anchor = selection_pixel(point, fit, s);
            update_draft(e, l, point);
        }
        return;
    }
    if (over_preview(e, l, point)) {
        if (e->compare && event->button == SDL_BUTTON_LEFT) {
            e->wiping = true;
            wipe_to(e, l, point.x);
        } else if (e->zoom > 100 &&
                   (event->button == SDL_BUTTON_LEFT || event->button == SDL_BUTTON_MIDDLE)) {
            e->panning = true;
        }
        return;
    }
    if (event->button != SDL_BUTTON_LEFT) {
        return;
    }
    e->keyboard = false;
    if (e->image.working && adjustable(e) && SDL_PointInRect(&point, &l->slider)) {
        e->sliding = true;
        slide_to(e, l->slider, point.x);
        return;
    }
    for (int i = 0; i < CONTROL_COUNT; ++i) {
        if (enabled(e, i) && SDL_PointInRect(&point, &l->buttons[i])) {
            e->focus = i;
            activate(e, i);
            break;
        }
    }
}

static bool handle(Editor *e, const SDL_Event *event)
{
    Layout l = layout_for(e->window);
    switch (event->type) {
    case SDL_QUIT:
        e->running = !discard(e);
        return false;
    case SDL_WINDOWEVENT:
        if (event->window.event == SDL_WINDOWEVENT_LEAVE ||
            event->window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
            event->window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
            e->dragging_area = false;
            e->hovering = false;
            e->sliding = e->wiping = e->panning = false;
            return true;
        }
        return event->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
               event->window.event == SDL_WINDOWEVENT_EXPOSED;
    case SDL_KEYDOWN:
        key(e, &event->key);
        return true;
    case SDL_MOUSEBUTTONDOWN:
        pointer_down(e, &l, &event->button);
        return true;
    case SDL_MOUSEMOTION: {
        e->pointer = (SDL_Point){event->motion.x, event->motion.y};
        bool was_hovering = e->hovering;
        e->hovering = over_preview(e, &l, e->pointer);
        if (e->dragging_area) {
            update_draft(e, &l, e->pointer);
            return true;
        }
        if (e->sliding && (event->motion.state & SDL_BUTTON_LMASK)) {
            slide_to(e, l.slider, e->pointer.x);
            return true;
        }
        if (e->wiping && (event->motion.state & SDL_BUTTON_LMASK)) {
            wipe_to(e, &l, e->pointer.x);
            return true;
        }
        if (e->panning && (event->motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_MMASK))) {
            e->pan_x = SDL_clamp(e->pan_x + event->motion.xrel, -l.width, l.width);
            e->pan_y = SDL_clamp(e->pan_y + event->motion.yrel, -l.height, l.height);
            return true;
        }
        return was_hovering || e->hovering;
    }
    case SDL_MOUSEBUTTONUP:
        if (e->dragging_area && event->button.button == SDL_BUTTON_LEFT) {
            update_draft(e, &l, (SDL_Point){event->button.x, event->button.y});
            e->select_tool = e->dragging_area = false;
            if (image_select(&e->image, e->draft)) {
                swprintf(e->status, 512, L"Selected %d x %d at (%d, %d). Apply a filter or crop.",
                         e->draft.w, e->draft.h, e->draft.x, e->draft.y);
            }
            return true;
        }
        e->sliding = e->wiping = e->panning = false;
        return false;
    case SDL_MOUSEWHEEL:
        if (!e->dragging_area && e->hovering && event->wheel.y) {
            int delta = event->wheel.y > 0 ? 25 : -25;
            zoom_by(e, event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -delta : delta);
            return true;
        }
        return false;
    case SDL_DROPFILE: {
        wchar_t path[PATH_CAP];
        if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, event->drop.file, -1, path, PATH_CAP) &&
            discard(e)) {
            load(e, path);
        }
        SDL_free(event->drop.file);
        return true;
    }
    default:
        return false;
    }
}

static void teardown(Editor *e)
{
    SDL_DestroyTexture(e->before);
    SDL_DestroyTexture(e->after);
    image_clear(&e->image);
    SDL_DestroyRenderer(e->renderer);
    SDL_DestroyWindow(e->window);
    SDL_Quit();
}

static bool capture(Editor *e, const wchar_t *filename)
{
    Layout l = layout_for(e->window);
    SDL_Surface *frame = SDL_CreateRGBSurfaceWithFormat(
        0, l.width, l.height, 24, SDL_PIXELFORMAT_RGB24);
    char *path = utf8(filename);
    draw(e);
    bool ok = frame && path &&
              SDL_RenderReadPixels(e->renderer, NULL, SDL_PIXELFORMAT_RGB24,
                                   frame->pixels, frame->pitch) == 0 &&
              SDL_SaveBMP(frame, path) == 0;
    SDL_FreeSurface(frame);
    SDL_free(path);
    return ok;
}

static void press_button(Editor *e, int control)
{
    SDL_Rect button = layout_for(e->window).buttons[control];
    SDL_Event event = {.type = SDL_MOUSEBUTTONDOWN};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = button.x + button.w / 2;
    event.button.y = button.y + button.h / 2;
    handle(e, &event);
}

static bool verify_export(Editor *e, const wchar_t *filename)
{
    Image reopened = {0};
    char *path = utf8(filename);
    bool valid = path && image_load(&reopened, path) &&
                 reopened.working->w == e->image.working->w &&
                 reopened.working->h == e->image.working->h;
    if (valid) {
        SDL_Surface *a = e->image.working;
        SDL_Surface *b = reopened.working;
        for (int y = 0; valid && y < a->h; ++y) {
            valid = memcmp((const Uint8 *)a->pixels + (size_t)y * a->pitch,
                           (const Uint8 *)b->pixels + (size_t)y * b->pitch,
                           (size_t)a->w * 3) == 0;
        }
    }
    image_clear(&reopened);
    SDL_free(path);
    return valid;
}

static bool smoke_test(Editor *e, wchar_t **paths, bool advanced)
{
    if (!load(e, paths[0])) {
        return false;
    }
    if (advanced) {
        press_button(e, FILTER_FIRST + FILTER_SEPIA);
        press_button(e, APPLY_FILTER);
        press_button(e, FILTER_FIRST + FILTER_SATURATION);
        adjust(e, 140);
        press_button(e, APPLY_FILTER);
        press_button(e, TAB_TRANSFORM);
        press_button(e, TRANSFORM_FIRST + FLIP_HORIZONTAL);
        press_button(e, APPLY_FILTER);
        press_button(e, TRANSFORM_FIRST + RESIZE);
        press_button(e, APPLY_FILTER);
        int resized = e->image.working->w;
        if (resized >= e->image.original->w || e->image.edits != 4) {
            return false;
        }
        press_button(e, UNDO);
        if (e->image.edits != 3 || e->image.working->w != e->image.original->w) {
            return false;
        }
        press_button(e, REDO);
        if (e->image.edits != 4 || e->image.working->w != resized) {
            return false;
        }
        press_button(e, TAB_VIEW);
        press_button(e, ZOOM_IN);
        if (e->zoom != 125) {
            return false;
        }
        press_button(e, ZOOM_FIT);
        press_button(e, COMPARE);
        Layout l = layout_for(e->window);
        SDL_Rect well = well_for(l.wipe);
        SDL_Event motion = {.type = SDL_MOUSEMOTION};
        motion.motion.x = well.x + well.w * 3 / 4;
        motion.motion.y = well.y + well.h * 2 / 3;
        handle(e, &motion);
        if (!e->compare || e->zoom != 100 || !e->hovering) {
            return false;
        }
    } else {
        press_button(e, FILTER_FIRST + FILTER_GRAYSCALE);
        press_button(e, APPLY_FILTER);
        press_button(e, FILTER_FIRST + FILTER_BRIGHTNESS);
        adjust(e, 35);
        press_button(e, APPLY_FILTER);
        if (e->image.edits != 2) {
            return false;
        }
    }
    return save(e, paths[1]) && capture(e, paths[2]) && verify_export(e, paths[1]);
}

static void drag_preview(Editor *e, SDL_Point start, SDL_Point end)
{
    SDL_Event event = {.type = SDL_MOUSEBUTTONDOWN};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = start.x;
    event.button.y = start.y;
    handle(e, &event);

    event = (SDL_Event){.type = SDL_MOUSEMOTION};
    event.motion.x = end.x;
    event.motion.y = end.y;
    event.motion.xrel = end.x - start.x;
    event.motion.yrel = end.y - start.y;
    event.motion.state = SDL_BUTTON_LMASK;
    handle(e, &event);

    event = (SDL_Event){.type = SDL_MOUSEBUTTONUP};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = end.x;
    event.button.y = end.y;
    handle(e, &event);
}

static bool smoke_selection(Editor *e, wchar_t **paths)
{
    if (!load(e, paths[0])) {
        return false;
    }
    Layout l = layout_for(e->window);
    SDL_Rect well = well_for(l.edited);
    SDL_Rect fit = image_fit(e, well, e->image.working->w, e->image.working->h);
    SDL_Point end = {fit.x + 60, fit.y + 135};
    SDL_Point start = {fit.x + 319, fit.y + 238};
    press_button(e, TAB_VIEW);
    press_button(e, ZOOM_IN);
    drag_preview(e, end, start);
    if (e->pan_x != 259 || e->pan_y != 103) {
        return false;
    }
    // With zoom and pan active, a drag belongs to the armed tool only.
    press_button(e, SELECT_AREA);
    SDL_Rect zoomed = image_fit(e, well, e->image.working->w, e->image.working->h);
    SDL_Point inside = {zoomed.x + 7, zoomed.y + 7};
    drag_preview(e, inside, (SDL_Point){inside.x + 6, inside.y + 9});
    SDL_Rect zoom_selection = image_selection(&e->image);
    if (zoom_selection.x != 7 * e->image.working->w / zoomed.w ||
        zoom_selection.y != 7 * e->image.working->h / zoomed.h || e->pan_x != 259) {
        return false;
    }
    press_button(e, CLEAR_AREA);
    press_button(e, ZOOM_FIT);
    press_button(e, COMPARE);
    drag_preview(e, end, start);
    if (!e->compare || e->wipe_percent <= 50) {
        return false;
    }
    press_button(e, SELECT_AREA);
    if (e->compare || !e->select_tool) {
        return false;
    }
    drag_preview(e, start, end);
    SDL_Rect area = image_selection(&e->image);
    if (area.w <= 0 || e->select_tool || e->image.edits) {
        return false;
    }
    press_button(e, TAB_FILTERS);
    press_button(e, FILTER_FIRST + FILTER_SEPIA);
    press_button(e, APPLY_FILTER);
    press_button(e, FILTER_FIRST + FILTER_BRIGHTNESS);
    adjust(e, 35);
    press_button(e, APPLY_FILTER);
    if (e->image.edits != 2 || !save(e, paths[1]) || !verify_export(e, paths[1])) {
        return false;
    }
    if (save(e, paths[0])) {
        return false;
    }
    press_button(e, CROP_AREA);
    if (e->image.working->w != area.w || e->image.working->h != area.h ||
        !save(e, paths[2]) || !verify_export(e, paths[2])) {
        return false;
    }
    press_button(e, UNDO);
    SDL_Rect restored = image_selection(&e->image);
    if (!SDL_RectEquals(&restored, &area) || !verify_export(e, paths[1]) || !capture(e, paths[3])) {
        return false;
    }
    press_button(e, REDO);
    return !image_selection(&e->image).w && verify_export(e, paths[2]);
}

static bool smoke_effects(Editor *e, wchar_t **paths)
{
    if (!load(e, paths[0])) {
        return false;
    }
    press_button(e, TAB_LOOKS);
    press_button(e, PRESET_FIRST + PRESET_VINTAGE);
    press_button(e, APPLY_FILTER);
    if (e->image.edits != 1) {
        return false;
    }
    press_button(e, UNDO);
    if (e->image.edits != 0 || image_is_dirty(&e->image)) {
        return false;
    }
    press_button(e, REDO);
    Layout l = layout_for(e->window);
    SDL_Rect well = well_for(l.edited);
    SDL_Surface *s = e->image.working;
    SDL_Rect fit = image_fit(e, well, s->w, s->h);
    SDL_Point start = {fit.x + 60, fit.y + 135}, end = {fit.x + 319, fit.y + 238};
    press_button(e, SELECT_AREA);
    drag_preview(e, start, end);
    SDL_Rect expected = {111, 252, 484, 193};
    SDL_Rect area = image_selection(&e->image);
    if (!SDL_RectEquals(&area, &expected)) {
        return false;
    }
    // Esc abandons a replacement draft and leaves the established selection.
    press_button(e, SELECT_AREA);
    SDL_Event event = {.type = SDL_MOUSEBUTTONDOWN};
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = start.x + 25;
    event.button.y = start.y + 25;
    handle(e, &event);
    event = (SDL_Event){.type = SDL_KEYDOWN};
    event.key.keysym.sym = SDLK_ESCAPE;
    handle(e, &event);
    area = image_selection(&e->image);
    if (e->dragging_area || !SDL_RectEquals(&area, &expected)) {
        return false;
    }
    press_button(e, TAB_EFFECTS);
    press_button(e, EFFECT_FIRST + EFFECT_BLUR);
    press_button(e, APPLY_FILTER);
    press_button(e, EFFECT_FIRST + EFFECT_SHARPEN);
    press_button(e, APPLY_FILTER);
    press_button(e, EFFECT_FIRST + EFFECT_EDGES);
    press_button(e, APPLY_FILTER);
    press_button(e, UNDO);
    press_button(e, EFFECT_FIRST + EFFECT_EMBOSS);
    press_button(e, APPLY_FILTER);
    press_button(e, UNDO);
    press_button(e, EFFECT_FIRST + EFFECT_AUTO_CONTRAST);
    press_button(e, APPLY_FILTER);
    press_button(e, TAB_LOOKS);
    press_button(e, PRESET_FIRST + PRESET_VIVID);
    press_button(e, APPLY_FILTER);
    if (e->image.edits != 5 || !save(e, paths[1]) || !verify_export(e, paths[1])) {
        return false;
    }
    press_button(e, UNDO);
    if (e->image.edits != 4) {
        return false;
    }
    press_button(e, REDO);
    press_button(e, CROP_AREA);
    if (!save(e, paths[2]) || !verify_export(e, paths[2])) {
        return false;
    }
    press_button(e, UNDO);
    area = image_selection(&e->image);
    if (!SDL_RectEquals(&area, &expected) || !verify_export(e, paths[1]) || !capture(e, paths[3])) {
        return false;
    }
    press_button(e, REDO);
    if (!verify_export(e, paths[2])) {
        return false;
    }
    // The compact layout keeps every visible control inside its panel.
    SDL_SetWindowSize(e->window, 960, 700);
    l = layout_for(e->window);
    for (int i = 0; i < CONTROL_COUNT; ++i) {
        SDL_Rect b = l.buttons[i];
        if (visible(e, i) && (b.x < PAD || b.y < 0 || b.x + b.w > l.width - PAD ||
                             b.y + b.h > l.height - 70)) {
            return false;
        }
    }
    return true;
}

int run_editor(int argc, wchar_t **argv)
{
    Editor e = {.tab = TAB_FILTERS, .zoom = 100, .wipe_percent = 50, .running = true};
    reset_settings(&e);
    bool advanced = argc > 1 && wcscmp(argv[1], L"--smoke-test-v2") == 0;
    bool selection = argc > 1 && wcscmp(argv[1], L"--smoke-test-v3") == 0;
    bool effects = argc > 1 && wcscmp(argv[1], L"--smoke-test-v4") == 0;
    bool smoke = effects || selection || advanced || (argc > 1 && wcscmp(argv[1], L"--smoke-test") == 0);
    if (smoke && argc != (selection || effects ? 6 : 5)) {
        return 2;
    }
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        sdl_error(&e, L"Could not initialize SDL2");
        if (!smoke) {
            MessageBoxW(NULL, e.status, L"Assembly Photo Editor", MB_OK | MB_ICONERROR);
        }
        return 1;
    }
    e.window = SDL_CreateWindow("Assembly Photo Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                 INITIAL_W, INITIAL_H, smoke ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE);
    if (e.window) {
        SDL_SetWindowMinimumSize(e.window, 960, 700);
        if (!smoke) {
            e.renderer = SDL_CreateRenderer(e.window, -1, SDL_RENDERER_ACCELERATED);
        }
        if (!e.renderer) {
            e.renderer = SDL_CreateRenderer(e.window, -1, SDL_RENDERER_SOFTWARE);
        }
        SDL_SysWMinfo window = {0};
        SDL_VERSION(&window.version);
        if (SDL_GetWindowWMInfo(e.window, &window) && window.subsystem == SDL_SYSWM_WINDOWS) {
            e.owner = window.info.win.window;
        }
    }
    if (!e.renderer) {
        sdl_error(&e, L"Could not create the editor window");
        if (!smoke) {
            MessageBoxW(NULL, e.status, L"Assembly Photo Editor", MB_OK | MB_ICONERROR);
        }
        teardown(&e);
        return 1;
    }
    if (smoke) {
        bool passed = effects ? smoke_effects(&e, argv + 2) : selection ? smoke_selection(&e, argv + 2) : smoke_test(&e, argv + 2, advanced);
        teardown(&e);
        return passed ? 0 : 1;
    }
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    status(&e, L"Open a BMP or drop one onto the editor.");
    if (argc > 1) {
        load(&e, argv[1]);
    }

    bool redraw = true;
    while (e.running) {
        if (redraw) {
            draw(&e);
            SDL_RenderPresent(e.renderer);
            redraw = false;
        }
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) {
            break;
        }
        do {
            redraw |= handle(&e, &event);
        } while (e.running && SDL_PollEvent(&event));
    }
    teardown(&e);
    return 0;
}
