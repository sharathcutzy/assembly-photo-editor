#include "image.h"

#include <limits.h>

extern void grayscale_row(Uint8 *rgb, int pixels);
extern void invert_row(Uint8 *rgb, int pixels);
extern void brightness_row(Uint8 *rgb, int pixels, int offset);
extern void contrast_row(Uint8 *rgb, int pixels, int percent);

static bool fail(const char *message)
{
    SDL_SetError("%s", message);
    return false;
}

void image_clear(Image *image)
{
    SDL_FreeSurface(image->original);
    SDL_FreeSurface(image->working);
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
    next.working = SDL_ConvertSurfaceFormat(next.original, SDL_PIXELFORMAT_RGB24, 0);
    if (!next.working) {
        image_clear(&next);
        return false;
    }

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

bool image_apply(Image *image, Filter filter, int setting)
{
    SDL_Surface *surface = image->working;
    if (!surface) {
        return fail("Open a BMP before applying a filter");
    }
    if (filter < FILTER_GRAYSCALE || filter > FILTER_CONTRAST ||
        (filter == FILTER_BRIGHTNESS && (setting < -255 || setting > 255)) ||
        (filter == FILTER_CONTRAST && (setting < 0 || setting > 200))) {
        return fail("Filter setting is out of range");
    }
    if (SDL_LockSurface(surface) < 0) {
        return false;
    }

    for (int y = 0; y < surface->h; ++y) {
        Uint8 *row = (Uint8 *)surface->pixels + (size_t)y * surface->pitch;
        switch (filter) {
        case FILTER_GRAYSCALE:
            grayscale_row(row, surface->w);
            break;
        case FILTER_INVERT:
            invert_row(row, surface->w);
            break;
        case FILTER_BRIGHTNESS:
            brightness_row(row, surface->w, setting);
            break;
        case FILTER_CONTRAST:
            contrast_row(row, surface->w, setting);
            break;
        }
    }

    SDL_UnlockSurface(surface);
    ++image->edits;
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
    SDL_FreeSurface(image->working);
    image->working = reset;
    image->edits = 0;
    return true;
}
