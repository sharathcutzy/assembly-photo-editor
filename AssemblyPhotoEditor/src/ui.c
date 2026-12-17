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

enum { INITIAL_W = 1180, INITIAL_H = 714, SIDE_W = 246, PAD = 24, PATH_CAP = 32768 };
enum { CHOOSE_OPEN, CHOOSE_SAVE, SELECT_GRAY, SELECT_INVERT, SELECT_BRIGHT,
       SELECT_CONTRAST, APPLY_FILTER, RESET_IMAGE, CONTROL_COUNT };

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
    int brightness;
    int contrast;
    int focus;
    bool keyboard;
    bool sliding;
    bool unsaved;
    bool running;
} Editor;

typedef struct Layout {
    int width, height;
    SDL_Rect buttons[CONTROL_COUNT];
    SDL_Rect slider;
    SDL_Rect original;
    SDL_Rect edited;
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
    l.buttons[CHOOSE_OPEN] = (SDL_Rect){l.width - 238, 27, 97, 38};
    l.buttons[CHOOSE_SAVE] = (SDL_Rect){l.width - 131, 27, 107, 38};
    for (int filter = 0; filter < 4; ++filter) {
        l.buttons[SELECT_GRAY + filter] = (SDL_Rect){PAD + 14, 159 + 43 * filter, SIDE_W - 28, 35};
    }
    l.slider = (SDL_Rect){PAD + 23, 385, SIDE_W - 46, 30};
    l.buttons[APPLY_FILTER] = (SDL_Rect){PAD + 14, 432, SIDE_W - 28, 39};
    l.buttons[RESET_IMAGE] = (SDL_Rect){PAD + 14, 484, SIDE_W - 28, 35};

    int left = PAD + SIDE_W + 17;
    int available = l.width - left - PAD - 14;
    l.original = (SDL_Rect){left, 111, available / 2, l.height - 193};
    l.edited = (SDL_Rect){left + l.original.w + 14, 111, available - l.original.w, l.original.h};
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
    static const wchar_t *names[] = {L"Grayscale", L"Invert", L"Brightness", L"Contrast"};
    return names[filter];
}

static bool enabled(const Editor *e, int control)
{
    return control == CHOOSE_OPEN ||
           (e->image.working && (control != RESET_IMAGE || e->image.edits > 0));
}

static void button(Editor *e, const Layout *l, int control, const wchar_t *name, bool primary)
{
    SDL_Rect rect = l->buttons[control];
    bool usable = enabled(e, control);
    bool chosen = control == SELECT_GRAY + (int)e->filter && usable;
    SDL_Color fill_color = primary && usable ? accent : chosen ? deep : panel;
    SDL_Color edge = usable && chosen ? accent : line;
    fill(e->renderer, rect, fill_color);
    outline(e->renderer, rect, edge);
    if (e->keyboard && e->focus == control && usable) {
        outline(e->renderer, (SDL_Rect){rect.x - 3, rect.y - 3, rect.w + 6, rect.h + 6}, accent);
    }
    label(e->renderer, (SDL_Rect){rect.x + 9, rect.y, rect.w - 18, rect.h},
          name, 15, FW_SEMIBOLD, !usable ? muted : primary ? bg : ink,
          control < SELECT_GRAY || control > SELECT_CONTRAST);
}

static SDL_Rect image_fit(SDL_Rect frame, int w, int h)
{
    SDL_Rect fit = frame;
    if ((long long)frame.w * h > (long long)frame.h * w) {
        fit.w = SDL_max(1, (int)((long long)frame.h * w / h));
    } else {
        fit.h = SDL_max(1, (int)((long long)frame.w * h / w));
    }
    fit.x += (frame.w - fit.w) / 2;
    fit.y += (frame.h - fit.h) / 2;
    return fit;
}

static void preview(Editor *e, SDL_Rect box, const wchar_t *title, SDL_Texture *image)
{
    fill(e->renderer, box, panel);
    outline(e->renderer, box, line);
    label(e->renderer, (SDL_Rect){box.x + 14, box.y + 7, box.w - 28, 31},
          title, 17, FW_SEMIBOLD, ink, false);
    SDL_Rect well = {box.x + 9, box.y + 45, box.w - 18, box.h - 54};
    fill(e->renderer, well, canvas);
    if (image) {
        SDL_Rect fit = image_fit(well, e->image.original->w, e->image.original->h);
        SDL_RenderCopy(e->renderer, image, NULL, &fit);
    } else {
        label(e->renderer, (SDL_Rect){well.x + 12, well.y + well.h / 2 - 14, well.w - 24, 28},
              e->image.working ? L"Preview unavailable" : L"Open or drop a BMP", 15, FW_NORMAL,
              muted, true);
    }
}

static int setting(const Editor *e)
{
    if (e->filter == FILTER_BRIGHTNESS) {
        return e->brightness;
    }
    return e->filter == FILTER_CONTRAST ? e->contrast : 0;
}

static bool adjustable(const Editor *e)
{
    return e->filter == FILTER_BRIGHTNESS || e->filter == FILTER_CONTRAST;
}

static void draw(Editor *e)
{
    Layout l = layout_for(e->window);
    SDL_Renderer *r = e->renderer;
    fill(r, (SDL_Rect){0, 0, l.width, l.height}, bg);
    fill(r, (SDL_Rect){PAD, 30, 5, 33}, accent);
    label(r, (SDL_Rect){PAD + 16, 15, l.width - 312, 49},
          L"Assembly Photo Editor", 30, FW_SEMIBOLD, ink, false);
    label(r, (SDL_Rect){PAD + 17, 59, l.width - 312, 23},
          L"BMP editor  /  x86-64 NASM", 14, FW_NORMAL, muted, false);
    fill(r, (SDL_Rect){PAD, 95, l.width - PAD * 2, 1}, line);

    SDL_Rect side = {PAD, 111, SIDE_W, l.height - 193};
    fill(r, side, panel);
    outline(r, side, line);
    label(r, (SDL_Rect){PAD + 14, 119, SIDE_W - 28, 33}, L"Filters", 18, FW_SEMIBOLD, ink, false);

    button(e, &l, CHOOSE_OPEN, L"Open BMP", false);
    button(e, &l, CHOOSE_SAVE, L"Save BMP", true);
    for (int filter = 0; filter < 4; ++filter) {
        button(e, &l, SELECT_GRAY + filter, filter_name((Filter)filter), false);
    }

    fill(r, (SDL_Rect){PAD + 14, 337, SIDE_W - 28, 1}, line);
    if (adjustable(e)) {
        wchar_t amount[32];
        bool bright = e->filter == FILTER_BRIGHTNESS;
        swprintf(amount, 32, bright ? L"%+d levels" : L"%d%%", setting(e));
        label(r, (SDL_Rect){PAD + 14, 348, SIDE_W - 28, 28},
              amount, 16, FW_SEMIBOLD, ink, false);
        SDL_Rect track = {l.slider.x, l.slider.y + 13, l.slider.w, 4};
        fill(r, track, line);
        int offset = bright ? e->brightness + 255 : e->contrast;
        int range = bright ? 510 : 200;
        int x = track.x + (track.w - 1) * offset / range;
        fill(r, (SDL_Rect){x - 5, track.y - 4, 11, 12}, accent);
        if (e->keyboard && e->focus == APPLY_FILTER) {
            label(r, (SDL_Rect){PAD + 14, 410, SIDE_W - 28, 18},
                  L"Left / Right to adjust", 13, FW_NORMAL, muted, false);
        }
    } else {
        label(r, (SDL_Rect){PAD + 14, 348, SIDE_W - 28, 30},
              e->filter == FILTER_GRAYSCALE ? L"Average the RGB channels" : L"Reverse each RGB channel",
              14, FW_NORMAL, muted, false);
    }
    button(e, &l, APPLY_FILTER, L"Apply filter", true);
    button(e, &l, RESET_IMAGE, L"Reset edits", false);
    preview(e, l.original, L"Original", e->before);

    wchar_t edited[48];
    swprintf(edited, 48, L"Edited  (%u %ls)", e->image.edits, e->image.edits == 1 ? L"edit" : L"edits");
    preview(e, l.edited, edited, e->after);
    fill(r, (SDL_Rect){PAD, l.height - 64, l.width - PAD * 2, 1}, line);
    label(r, (SDL_Rect){PAD, l.height - 59, l.width - PAD * 2, 25},
          e->status, 14, FW_SEMIBOLD, ink, false);
    label(r, (SDL_Rect){PAD, l.height - 34, l.width - PAD * 2, 22},
          L"Ctrl+O  Open    Ctrl+S  Save    Tab  Move focus    Enter  Activate",
          13, FW_NORMAL, muted, false);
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
    e->unsaved = false;
    e->brightness = 0;
    e->contrast = 100;
    swprintf(e->source, PATH_CAP, L"%ls", path);
    swprintf(e->status, 512, L"Opened %.360ls  (%d x %d)", file_name(path),
             next.original->w, next.original->h);
    return true;
}

static bool update_preview(Editor *e)
{
    SDL_Texture *after = SDL_CreateTextureFromSurface(e->renderer, e->image.working);
    SDL_DestroyTexture(e->after);
    e->after = after;
    if (!after) {
        sdl_error(e, L"Could not update preview");
        return false;
    }
    return true;
}

static bool apply(Editor *e)
{
    if (!image_apply(&e->image, e->filter, setting(e))) {
        sdl_error(e, L"Could not apply filter");
        return false;
    }
    e->unsaved = true;
    if (!update_preview(e)) {
        return false;
    }
    swprintf(e->status, 512, L"Applied %ls to the working image", filter_name(e->filter));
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
    e->unsaved = false;
    swprintf(e->status, 512, L"Saved %.425ls", file_name(path));
    return true;
}

static bool discard(Editor *e)
{
    return !e->unsaved || MessageBoxW(e->owner, L"Discard unsaved edits?",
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

static void activate(Editor *e, int control)
{
    if (!enabled(e, control)) {
        return;
    }
    if (control == CHOOSE_OPEN || control == CHOOSE_SAVE) {
        file_dialog(e, control == CHOOSE_SAVE);
    } else if (control >= SELECT_GRAY && control <= SELECT_CONTRAST) {
        e->filter = (Filter)(control - SELECT_GRAY);
    } else if (control == APPLY_FILTER) {
        apply(e);
    } else if (image_reset(&e->image)) {
        e->unsaved = false;
        if (update_preview(e)) {
            status(e, L"Reset the working image to its original pixels.");
        }
    } else {
        sdl_error(e, L"Could not reset image");
    }
}

static void adjust(Editor *e, int value)
{
    if (e->filter == FILTER_BRIGHTNESS) {
        e->brightness = SDL_clamp(value, -255, 255);
    } else {
        e->contrast = SDL_clamp(value, 0, 200);
    }
}

static void slide_to(Editor *e, SDL_Rect slider, int x)
{
    int start = e->filter == FILTER_BRIGHTNESS ? -255 : 0;
    int range = e->filter == FILTER_BRIGHTNESS ? 510 : 200;
    int offset = SDL_clamp(x - slider.x, 0, slider.w - 1);
    adjust(e, start + (offset * range + (slider.w - 1) / 2) / (slider.w - 1));
}

static void key(Editor *e, const SDL_KeyboardEvent *key)
{
    SDL_Keycode sym = key->keysym.sym;
    Uint16 mod = key->keysym.mod;
    e->keyboard = true;
    if ((mod & KMOD_CTRL) && (sym == SDLK_o || sym == SDLK_s) && !key->repeat) {
        activate(e, sym == SDLK_o ? CHOOSE_OPEN : CHOOSE_SAVE);
    } else if (sym == SDLK_TAB && !key->repeat) {
        int step = mod & KMOD_SHIFT ? -1 : 1;
        do {
            e->focus = (e->focus + CONTROL_COUNT + step) % CONTROL_COUNT;
        } while (!enabled(e, e->focus));
    } else if ((sym == SDLK_RETURN || sym == SDLK_SPACE) && !key->repeat) {
        activate(e, e->focus);
    } else if (e->image.working && adjustable(e) && (sym == SDLK_LEFT || sym == SDLK_RIGHT)) {
        adjust(e, setting(e) + (sym == SDLK_LEFT ? -5 : 5));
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
        return event->window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
               event->window.event == SDL_WINDOWEVENT_EXPOSED;
    case SDL_KEYDOWN:
        key(e, &event->key);
        return true;
    case SDL_MOUSEBUTTONDOWN:
        if (event->button.button == SDL_BUTTON_LEFT) {
            SDL_Point point = {event->button.x, event->button.y};
            e->keyboard = false;
            if (e->image.working && adjustable(e) && SDL_PointInRect(&point, &l.slider)) {
                e->sliding = true;
                slide_to(e, l.slider, point.x);
            } else {
                for (int i = 0; i < CONTROL_COUNT; ++i) {
                    if (SDL_PointInRect(&point, &l.buttons[i]) && enabled(e, i)) {
                        e->focus = i;
                        activate(e, i);
                        break;
                    }
                }
            }
        }
        return true;
    case SDL_MOUSEMOTION:
        if (e->sliding && (event->motion.state & SDL_BUTTON_LMASK)) {
            slide_to(e, l.slider, event->motion.x);
            return true;
        }
        return false;
    case SDL_MOUSEBUTTONUP:
        e->sliding = false;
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

static bool smoke_test(Editor *e, wchar_t **paths)
{
    if (!load(e, paths[0])) {
        return false;
    }
    activate(e, SELECT_GRAY);
    if (!apply(e)) {
        return false;
    }
    activate(e, SELECT_BRIGHT);
    adjust(e, 35);
    if (!apply(e) || !save(e, paths[1]) || !capture(e, paths[2])) {
        return false;
    }

    Image reopened = {0};
    char *path = utf8(paths[1]);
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

int run_editor(int argc, wchar_t **argv)
{
    Editor e = {.contrast = 100, .running = true};
    bool smoke = argc > 1 && wcscmp(argv[1], L"--smoke-test") == 0;
    if (smoke && argc != 5) {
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
        SDL_SetWindowMinimumSize(e.window, 960, 635);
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
        bool passed = smoke_test(&e, argv + 2);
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
