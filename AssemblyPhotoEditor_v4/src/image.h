#ifndef IMAGE_H
#define IMAGE_H

#include <SDL.h>
#include <stdbool.h>

typedef enum Filter {
    FILTER_GRAYSCALE,
    FILTER_INVERT,
    FILTER_BRIGHTNESS,
    FILTER_CONTRAST,
    FILTER_SEPIA,
    FILTER_THRESHOLD,
    FILTER_SATURATION,
    FILTER_POSTERIZE,
    FILTER_COUNT
} Filter;

typedef enum Effect {
    EFFECT_BLUR,
    EFFECT_SHARPEN,
    EFFECT_EDGES,
    EFFECT_EMBOSS,
    EFFECT_AUTO_CONTRAST,
    EFFECT_COUNT
} Effect;

typedef enum Preset {
    PRESET_VINTAGE,
    PRESET_MONO,
    PRESET_VIVID,
    PRESET_COUNT
} Preset;

typedef enum Transform {
    ROTATE_LEFT,
    ROTATE_RIGHT,
    FLIP_HORIZONTAL,
    FLIP_VERTICAL,
    CENTER_CROP,
    RESIZE,
    TRANSFORM_COUNT
} Transform;

typedef struct Setting {
    int min;
    int max;
    int initial;
    int step;
} Setting;

enum { IMAGE_HISTORY_LIMIT = 17 };

typedef struct ImageFrame {
    SDL_Surface *surface;
    SDL_Rect selection;
    Uint64 revision;
    unsigned edits;
} ImageFrame;

typedef struct Image {
    SDL_Surface *original;
    SDL_Surface *working;
    unsigned edits;
    ImageFrame frames[IMAGE_HISTORY_LIMIT];
    unsigned count;
    unsigned cursor;
    Uint64 next_revision;
    Uint64 saved_revision;
    size_t history_bytes;
} Image;

// Initialize Image to {0} before first use. Failed edits and loads preserve it.
bool image_load(Image *image, const char *path);
bool image_save(const Image *image, const char *path);
bool image_apply(Image *image, Filter filter, int setting);
bool image_effect(Image *image, Effect effect);
bool image_preset(Image *image, Preset preset);
bool image_transform(Image *image, Transform transform, int percent);
SDL_Rect image_selection(const Image *image);
bool image_select(Image *image, SDL_Rect rect);
void image_deselect(Image *image);
bool image_crop_selection(Image *image);
bool image_reset(Image *image);
bool image_undo(Image *image);
bool image_redo(Image *image);
bool image_can_undo(const Image *image);
bool image_can_redo(const Image *image);
bool image_is_dirty(const Image *image);
void image_mark_saved(Image *image);
void image_clear(Image *image);
Setting filter_setting(Filter filter);
Setting transform_setting(Transform transform);

#endif
