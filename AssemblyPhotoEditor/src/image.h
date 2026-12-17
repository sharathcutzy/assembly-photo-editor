#ifndef IMAGE_H
#define IMAGE_H

#include <SDL.h>
#include <stdbool.h>

typedef enum Filter {
    FILTER_GRAYSCALE,
    FILTER_INVERT,
    FILTER_BRIGHTNESS,
    FILTER_CONTRAST
} Filter;

typedef struct Image {
    SDL_Surface *original;
    SDL_Surface *working;
    unsigned edits;
} Image;

// Initialize Image to {0} before first use. Failed loads preserve it.
bool image_load(Image *image, const char *path);
bool image_save(const Image *image, const char *path);
bool image_apply(Image *image, Filter filter, int setting);
bool image_reset(Image *image);
void image_clear(Image *image);

#endif
