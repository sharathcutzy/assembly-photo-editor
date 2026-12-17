#include "image.h"

#include <limits.h>
#include <string.h>

extern void grayscale_row(Uint8 *rgb, int pixels, int setting);
extern void invert_row(Uint8 *rgb, int pixels, int setting);
extern void brightness_row(Uint8 *rgb, int pixels, int offset);
extern void contrast_row(Uint8 *rgb, int pixels, int percent);
extern void sepia_row(Uint8 *rgb, int pixels, int setting);
extern void threshold_row(Uint8 *rgb, int pixels, int level);
extern void saturation_row(Uint8 *rgb, int pixels, int percent);
extern void posterize_row(Uint8 *rgb, int pixels, int bits);

typedef void (*RowFilter)(Uint8 *rgb, int pixels, int setting);

static const RowFilter row_filters[FILTER_COUNT] = {
    grayscale_row, invert_row, brightness_row, contrast_row,
    sepia_row, threshold_row, saturation_row, posterize_row
};

Setting filter_setting(Filter filter)
{
    static const Setting settings[FILTER_COUNT] = {
        [FILTER_BRIGHTNESS] = {-255, 255, 0, 5},
        [FILTER_CONTRAST] = {0, 200, 100, 5},
        [FILTER_THRESHOLD] = {0, 255, 128, 5},
        [FILTER_SATURATION] = {0, 200, 100, 5},
        [FILTER_POSTERIZE] = {1, 8, 3, 1},
    };
    return (filter >= 0 && filter < FILTER_COUNT) ? settings[filter] : (Setting){0};
}

Setting transform_setting(Transform transform)
{
    if (transform == CENTER_CROP) {
        return (Setting){10, 100, 80, 5};
    }
    return transform == RESIZE ? (Setting){10, 250, 75, 5} : (Setting){0};
}

static bool fail(const char *message)
{
    SDL_SetError("%s", message);
    return false;
}

static size_t surface_bytes(const SDL_Surface *surface)
{
    return (size_t)surface->pitch * surface->h;
}

static void release_frame(Image *image, unsigned index)
{
    SDL_Surface *surface = image->frames[index].surface;
    image->history_bytes -= surface_bytes(surface);
    SDL_FreeSurface(surface);
    image->frames[index] = (ImageFrame){0};
}

static void select_frame(Image *image, unsigned index)
{
    image->cursor = index;
    image->working = image->frames[index].surface;
    image->edits = image->frames[index].edits;
}

static void drop_oldest(Image *image)
{
    release_frame(image, 0);
    --image->count;
    memmove(image->frames, image->frames + 1, image->count * sizeof(image->frames[0]));
    image->frames[image->count] = (ImageFrame){0};
}

static void commit(Image *image, SDL_Surface *surface, Uint64 revision, unsigned edits, SDL_Rect selection)
{
    // Retain up to 16 prior images and bound the storage for ordinary photos.
    // A large image can use the budget itself, but its most recent undo survives.
    const size_t budget = (size_t)128 * 1024 * 1024;
    while (image->count > image->cursor + 1) {
        release_frame(image, --image->count);
    }
    const size_t bytes = surface_bytes(surface);
    while (image->count == IMAGE_HISTORY_LIMIT ||
           (image->count > 1 && (bytes >= budget || image->history_bytes > budget - bytes))) {
        drop_oldest(image);
    }
    image->frames[image->count] = (ImageFrame){.surface = surface, .revision = revision, .edits = edits, .selection = selection};
    image->history_bytes += bytes;
    select_frame(image, image->count++);
}

void image_clear(Image *image)
{
    for (unsigned i = 0; i < image->count; ++i) {
        release_frame(image, i);
    }
    SDL_FreeSurface(image->original);
    *image = (Image){0};
}

bool image_load(Image *image, const char *path)
{
    SDL_Surface *decoded = SDL_LoadBMP(path);
    if (!decoded) {
        return false;
    }
    if (decoded->w <= 0 || decoded->h <= 0 || decoded->w > INT_MAX / 3) {
        SDL_FreeSurface(decoded);
        return fail("Invalid BMP dimensions");
    }
    Image next = {0};
    next.original = SDL_ConvertSurfaceFormat(decoded, SDL_PIXELFORMAT_RGB24, 0);
    SDL_FreeSurface(decoded);
    if (!next.original) {
        return false;
    }
    SDL_Surface *working = SDL_ConvertSurfaceFormat(next.original, SDL_PIXELFORMAT_RGB24, 0);
    if (!working) {
        image_clear(&next);
        return false;
    }
    commit(&next, working, 0, 0, (SDL_Rect){0});
    image_clear(image);
    *image = next;
    return true;
}

bool image_save(const Image *image, const char *path)
{
    if (!image->working) {
        return fail("Open a BMP before saving");
    }
    return SDL_SaveBMP(image->working, path) == 0;
}

SDL_Rect image_selection(const Image *image)
{
    return image->count ? image->frames[image->cursor].selection : (SDL_Rect){0};
}

bool image_select(Image *image, SDL_Rect rect)
{
    SDL_Surface *s = image->working;
    if (!s || rect.x < 0 || rect.y < 0 || rect.w <= 0 || rect.h <= 0 ||
        rect.x > s->w - rect.w || rect.y > s->h - rect.h) {
        return fail("Selection is outside the image");
    }
    image->frames[image->cursor].selection = rect;
    return true;
}

void image_deselect(Image *image)
{
    if (image->count) {
        image->frames[image->cursor].selection = (SDL_Rect){0};
    }
}

bool image_crop_selection(Image *image)
{
    SDL_Rect rect = image_selection(image);
    if (SDL_RectEmpty(&rect)) {
        return fail("Select an area before cropping");
    }
    SDL_Surface *crop = SDL_CreateRGBSurfaceWithFormat(0, rect.w, rect.h, 24, SDL_PIXELFORMAT_RGB24);
    if (!crop) {
        return false;
    }
    if (SDL_BlitSurface(image->working, &rect, crop, NULL) != 0) {
        SDL_FreeSurface(crop);
        return false;
    }
    commit(image, crop, ++image->next_revision, image->edits + 1, (SDL_Rect){0});
    return true;
}

bool image_apply(Image *image, Filter filter, int setting)
{
    if (!image->working) {
        return fail("Open a BMP before applying a filter");
    }
    Setting limits = filter_setting(filter);
    if (filter < 0 || filter >= FILTER_COUNT || setting < limits.min || setting > limits.max) {
        return fail("Filter setting is out of range");
    }
    SDL_Surface *surface = SDL_ConvertSurfaceFormat(image->working, SDL_PIXELFORMAT_RGB24, 0);
    if (!surface) {
        return false;
    }
    if (SDL_LockSurface(surface) < 0) {
        SDL_FreeSurface(surface);
        return false;
    }
    SDL_Rect selection = image_selection(image);
    SDL_Rect region = selection.w ? selection : (SDL_Rect){0, 0, surface->w, surface->h};
    for (int y = region.y; y < region.y + region.h; ++y) {
        Uint8 *row = (Uint8 *)surface->pixels + (size_t)y * surface->pitch + (size_t)region.x * 3;
        row_filters[filter](row, region.w, setting);
    }
    SDL_UnlockSurface(surface);
    commit(image, surface, ++image->next_revision, image->edits + 1, selection);
    return true;
}

static int source_channel(const SDL_Surface *source, int x, int y, int channel)
{
    x = SDL_clamp(x, 0, source->w - 1);
    y = SDL_clamp(y, 0, source->h - 1);
    const Uint8 *row = (const Uint8 *)source->pixels + (size_t)y * source->pitch;
    return row[(size_t)x * 3 + channel];
}

static int effect_channel(const SDL_Surface *source, Effect effect, int x, int y, int channel)
{
    int center = source_channel(source, x, y, channel);
    switch (effect) {
    case EFFECT_BLUR: {
        int sum = 0;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                sum += source_channel(source, x + dx, y + dy, channel);
            }
        }
        return sum / 9;
    }
    case EFFECT_SHARPEN:
        return 5 * center - source_channel(source, x - 1, y, channel) -
               source_channel(source, x + 1, y, channel) - source_channel(source, x, y - 1, channel) -
               source_channel(source, x, y + 1, channel);
    case EFFECT_EDGES: {
        int edge = 4 * center - source_channel(source, x - 1, y, channel) -
                   source_channel(source, x + 1, y, channel) - source_channel(source, x, y - 1, channel) -
                   source_channel(source, x, y + 1, channel);
        return SDL_abs(edge);
    }
    case EFFECT_EMBOSS:
        return 128 + source_channel(source, x + 1, y + 1, channel) -
               source_channel(source, x - 1, y - 1, channel);
    case EFFECT_AUTO_CONTRAST:
    case EFFECT_COUNT:
        return center;
    }
    return center;
}

bool image_effect(Image *image, Effect effect)
{
    if (!image->working) {
        return fail("Open a BMP before applying an effect");
    }
    if (effect < 0 || effect >= EFFECT_COUNT) {
        return fail("Unknown image effect");
    }
    SDL_Surface *source = image->working;
    SDL_Surface *next = SDL_ConvertSurfaceFormat(source, SDL_PIXELFORMAT_RGB24, 0);
    if (!next) {
        return false;
    }
    if (SDL_LockSurface(source) < 0) {
        SDL_FreeSurface(next);
        return false;
    }
    if (SDL_LockSurface(next) < 0) {
        SDL_UnlockSurface(source);
        SDL_FreeSurface(next);
        return false;
    }
    SDL_Rect selection = image_selection(image);
    SDL_Rect region = selection.w ? selection : (SDL_Rect){0, 0, source->w, source->h};
    int low[3] = {255, 255, 255};
    int high[3] = {0, 0, 0};
    if (effect == EFFECT_AUTO_CONTRAST) {
        for (int y = region.y; y < region.y + region.h; ++y) {
            for (int x = region.x; x < region.x + region.w; ++x) {
                for (int channel = 0; channel < 3; ++channel) {
                    int value = source_channel(source, x, y, channel);
                    low[channel] = SDL_min(low[channel], value);
                    high[channel] = SDL_max(high[channel], value);
                }
            }
        }
    }
    for (int y = region.y; y < region.y + region.h; ++y) {
        Uint8 *row = (Uint8 *)next->pixels + (size_t)y * next->pitch;
        for (int x = region.x; x < region.x + region.w; ++x) {
            for (int channel = 0; channel < 3; ++channel) {
                int value = source_channel(source, x, y, channel);
                if (effect == EFFECT_AUTO_CONTRAST) {
                    int range = high[channel] - low[channel];
                    if (range) {
                        value = (value - low[channel]) * 255 / range;
                    }
                } else {
                    value = effect_channel(source, effect, x, y, channel);
                }
                row[(size_t)x * 3 + channel] = (Uint8)SDL_clamp(value, 0, 255);
            }
        }
    }
    SDL_UnlockSurface(next);
    SDL_UnlockSurface(source);
    commit(image, next, ++image->next_revision, image->edits + 1, selection);
    return true;
}

bool image_preset(Image *image, Preset preset)
{
    static const Filter first_filters[PRESET_COUNT] = {FILTER_SEPIA, FILTER_GRAYSCALE, FILTER_SATURATION};
    static const int first_settings[PRESET_COUNT] = {0, 0, 140};
    static const int contrast_settings[PRESET_COUNT] = {110, 125, 110};
    if (!image->working) {
        return fail("Open a BMP before applying a preset");
    }
    if (preset < 0 || preset >= PRESET_COUNT) {
        return fail("Unknown image preset");
    }
    SDL_Surface *next = SDL_ConvertSurfaceFormat(image->working, SDL_PIXELFORMAT_RGB24, 0);
    if (!next) {
        return false;
    }
    if (SDL_LockSurface(next) < 0) {
        SDL_FreeSurface(next);
        return false;
    }
    SDL_Rect selection = image_selection(image);
    SDL_Rect region = selection.w ? selection : (SDL_Rect){0, 0, next->w, next->h};
    for (int y = region.y; y < region.y + region.h; ++y) {
        Uint8 *row = (Uint8 *)next->pixels + (size_t)y * next->pitch + (size_t)region.x * 3;
        row_filters[first_filters[preset]](row, region.w, first_settings[preset]);
        contrast_row(row, region.w, contrast_settings[preset]);
    }
    SDL_UnlockSurface(next);
    commit(image, next, ++image->next_revision, image->edits + 1, selection);
    return true;
}

bool image_reset(Image *image)
{
    if (!image->original) {
        return fail("Open a BMP before resetting");
    }
    SDL_Surface *reset = SDL_ConvertSurfaceFormat(image->original, SDL_PIXELFORMAT_RGB24, 0);
    if (!reset) {
        return false;
    }
    commit(image, reset, 0, 0, (SDL_Rect){0});
    return true;
}

bool image_can_undo(const Image *image)
{
    return image->count && image->cursor > 0;
}

bool image_can_redo(const Image *image)
{
    return image->count && image->cursor + 1 < image->count;
}

bool image_undo(Image *image)
{
    if (!image_can_undo(image)) {
        return false;
    }
    select_frame(image, image->cursor - 1);
    return true;
}

bool image_redo(Image *image)
{
    if (!image_can_redo(image)) {
        return false;
    }
    select_frame(image, image->cursor + 1);
    return true;
}

bool image_is_dirty(const Image *image)
{
    return image->count && image->frames[image->cursor].revision != image->saved_revision;
}

void image_mark_saved(Image *image)
{
    if (image->count) {
        image->saved_revision = image->frames[image->cursor].revision;
    }
}

static void source_coordinates(Transform t, int x, int y, int w, int h,
                               int out_w, int out_h, int *source_x, int *source_y)
{
    switch (t) {
    case ROTATE_LEFT:
        *source_x = w - 1 - y;
        *source_y = x;
        break;
    case ROTATE_RIGHT:
        *source_x = y;
        *source_y = h - 1 - x;
        break;
    case FLIP_HORIZONTAL:
        *source_x = w - 1 - x;
        *source_y = y;
        break;
    case FLIP_VERTICAL:
        *source_x = x;
        *source_y = h - 1 - y;
        break;
    case CENTER_CROP:
        *source_x = x + (w - out_w) / 2;
        *source_y = y + (h - out_h) / 2;
        break;
    case RESIZE:
        *source_x = (int)(((Sint64)2 * x + 1) * w / (2LL * out_w));
        *source_y = (int)(((Sint64)2 * y + 1) * h / (2LL * out_h));
        break;
    case TRANSFORM_COUNT:
        break;
    }
}

bool image_transform(Image *image, Transform t, int percent)
{
    if (!image->working) {
        return fail("Open a BMP before transforming it");
    }
    Setting limits = transform_setting(t);
    if (t < 0 || t >= TRANSFORM_COUNT || percent < limits.min || percent > limits.max) {
        return fail("Transform setting is out of range");
    }
    SDL_Surface *source = image->working;
    int out_w = source->w, out_h = source->h;
    if (t == ROTATE_LEFT || t == ROTATE_RIGHT) {
        out_w = source->h;
        out_h = source->w;
    } else if (t == RESIZE || t == CENTER_CROP) {
        Sint64 w = ((Sint64)source->w * percent + 50) / 100;
        Sint64 h = ((Sint64)source->h * percent + 50) / 100;
        if (w > INT_MAX / 3 || h > INT_MAX || w * h > INT_MAX / 3) {
            return fail("The requested dimensions are too large");
        }
        out_w = (int)SDL_max(1, w);
        out_h = (int)SDL_max(1, h);
    }
    SDL_Surface *next = SDL_CreateRGBSurfaceWithFormat(0, out_w, out_h, 24, SDL_PIXELFORMAT_RGB24);
    if (!next) {
        return false;
    }
    if (SDL_LockSurface(source) < 0) {
        SDL_FreeSurface(next);
        return false;
    }
    if (SDL_LockSurface(next) < 0) {
        SDL_UnlockSurface(source);
        SDL_FreeSurface(next);
        return false;
    }
    for (int y = 0; y < out_h; ++y) {
        Uint8 *out = (Uint8 *)next->pixels + (size_t)y * next->pitch;
        for (int x = 0; x < out_w; ++x) {
            int sx = 0, sy = 0;
            source_coordinates(t, x, y, source->w, source->h, out_w, out_h, &sx, &sy);
            const Uint8 *in = (const Uint8 *)source->pixels + (size_t)sy * source->pitch + (size_t)sx * 3;
            memcpy(out + (size_t)x * 3, in, 3);
        }
    }
    SDL_UnlockSurface(next);
    SDL_UnlockSurface(source);
    commit(image, next, ++image->next_revision, image->edits + 1, (SDL_Rect){0});
    return true;
}
