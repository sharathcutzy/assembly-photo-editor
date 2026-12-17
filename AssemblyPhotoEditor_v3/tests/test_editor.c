#include "image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 3, HEIGHT = 2, ROW_BYTES = WIDTH * 3 };

static const Uint8 fixture[HEIGHT][ROW_BYTES] = {
    {0, 64, 255, 90, 150, 60, 128, 96, 250},
    {12, 245, 32, 255, 0, 11, 126, 129, 127}
};

extern void brightness_row(Uint8 *rgb, int pixels, int offset);
extern void contrast_row(Uint8 *rgb, int pixels, int percent);

static int passed;
static int failed;

static void check(bool ok, const char *test)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", test);
    if (ok) {
        ++passed;
    } else {
        ++failed;
    }
}

static Uint8 clamp(int value)
{
    return (Uint8)SDL_clamp(value, 0, 255);
}

static void reference(Uint8 result[HEIGHT][ROW_BYTES], Filter filter, int setting)
{
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < ROW_BYTES; ++x) {
            int channel = fixture[y][x];
            int base = x / 3 * 3;
            switch (filter) {
            case FILTER_INVERT:
                result[y][x] = (Uint8)(255 - channel);
                break;
            case FILTER_GRAYSCALE:
                result[y][x] = (Uint8)((fixture[y][base] + fixture[y][base + 1] + fixture[y][base + 2]) / 3);
                break;
            case FILTER_BRIGHTNESS:
                result[y][x] = clamp(channel + setting);
                break;
            case FILTER_CONTRAST:
                result[y][x] = clamp(128 + (channel - 128) * setting / 100);
                break;
            case FILTER_SEPIA: {
                static const int factors[3][3] = {{393, 769, 189}, {349, 686, 168}, {272, 534, 131}};
                const int *coeff = factors[x % 3];
                result[y][x] = clamp((fixture[y][base] * coeff[0] +
                                      fixture[y][base + 1] * coeff[1] +
                                      fixture[y][base + 2] * coeff[2]) / 1000);
                break;
            }
            case FILTER_THRESHOLD: {
                int average = (fixture[y][base] + fixture[y][base + 1] + fixture[y][base + 2]) / 3;
                result[y][x] = average >= setting ? 255 : 0;
                break;
            }
            case FILTER_SATURATION: {
                int average = (fixture[y][base] + fixture[y][base + 1] + fixture[y][base + 2]) / 3;
                result[y][x] = clamp(average + (channel - average) * setting / 100);
                break;
            }
            case FILTER_POSTERIZE: {
                int levels = 1 << setting;
                result[y][x] = (Uint8)((channel >> (8 - setting)) * 255 / (levels - 1));
                break;
            }
            case FILTER_COUNT:
                abort();
            }
        }
    }
}

static bool pixels_match(const SDL_Surface *image, const void *data)
{
    const Uint8 *expected = data;
    if (!image || image->w != WIDTH || image->h != HEIGHT ||
        image->format->format != SDL_PIXELFORMAT_RGB24 || image->pitch < ROW_BYTES) {
        return false;
    }
    for (int y = 0; y < HEIGHT; ++y) {
        if (memcmp((const Uint8 *)image->pixels + y * image->pitch, expected + y * ROW_BYTES, ROW_BYTES)) {
            return false;
        }
    }
    return true;
}

static bool make_fixture(const char *filename)
{
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, WIDTH, HEIGHT, 24, SDL_PIXELFORMAT_RGB24);
    if (!surface) {
        return false;
    }
    for (int y = 0; y < HEIGHT; ++y) {
        memcpy((Uint8 *)surface->pixels + y * surface->pitch, fixture[y], ROW_BYTES);
    }
    bool ok = SDL_SaveBMP(surface, filename) == 0;
    SDL_FreeSurface(surface);
    return ok;
}

static void check_filter(Image *image, Filter filter, int setting, const char *test)
{
    Uint8 expected[HEIGHT][ROW_BYTES];
    reference(expected, filter, setting);
    check(image_reset(image) && image_apply(image, filter, setting) &&
          pixels_match(image->working, expected) && pixels_match(image->original, fixture), test);
}

static void check_channel_range(void)
{
    enum { VALUES = 256 };
    Uint8 pixels[VALUES * 3];
    const int first[] = {-255, 0};
    const int last[] = {255, 200};
    const char *label[] = {
        "Brightness matches C for all 256 values at all 511 offsets",
        "Contrast matches C for all 256 values at all 201 factors"
    };
    for (size_t f = 0; f < 2; ++f) {
        bool matches = true;
        for (int setting = first[f]; matches && setting <= last[f]; ++setting) {
            for (int x = 0; x < VALUES * 3; ++x) {
                pixels[x] = (Uint8)(x / 3);
            }
            if (f == 0) {
                brightness_row(pixels, VALUES, setting);
            } else {
                contrast_row(pixels, VALUES, setting);
            }
            for (int x = 0; matches && x < VALUES * 3; ++x) {
                int channel = x / 3;
                int expected = f == 0 ? channel + setting : 128 + (channel - 128) * setting / 100;
                matches = pixels[x] == clamp(expected);
            }
        }
        check(matches, label[f]);
    }
}

static bool match_transform(const Image *image, int width, int height, const int *pixel_order)
{
    const SDL_Surface *surface = image->working;
    if (surface->w != width || surface->h != height) {
        return false;
    }
    for (int i = 0; i < width * height; ++i) {
        const Uint8 *pixel = (const Uint8 *)surface->pixels + (size_t)(i / width) * surface->pitch +
                             (size_t)(i % width) * 3;
        int source = pixel_order[i];
        if (memcmp(pixel, &fixture[source / WIDTH][source % WIDTH * 3], 3)) {
            return false;
        }
    }
    return true;
}

static void check_v2(const char *input)
{
    Image image = {0};
    if (!image_load(&image, input)) {
        check(false, "Load fixture for v2 checks");
        return;
    }
    check_filter(&image, FILTER_SEPIA, 0, "Sepia integer matrix matches independent RGB output");
    check_filter(&image, FILTER_THRESHOLD, 0, "Threshold at 0 yields white");
    check_filter(&image, FILTER_THRESHOLD, 100, "Threshold equality maps to white");
    check_filter(&image, FILTER_THRESHOLD, 255, "Threshold at 255 yields black for non-white pixels");
    check_filter(&image, FILTER_SATURATION, 0, "Zero saturation equals grayscale");
    check_filter(&image, FILTER_SATURATION, 100, "Saturation at 100 percent preserves the image");
    check_filter(&image, FILTER_SATURATION, 200, "Double saturation matches C and clamps");
    check_filter(&image, FILTER_POSTERIZE, 1, "One bit of posterization produces two channel levels");
    check_filter(&image, FILTER_POSTERIZE, 3, "Three bits of posterization produce eight levels");
    check_filter(&image, FILTER_POSTERIZE, 8, "Eight-bit posterization is the identity");

    check(image_reset(&image) && image_transform(&image, ROTATE_LEFT, 0) &&
          match_transform(&image, 2, 3, (const int[]){2, 5, 1, 4, 0, 3}),
          "Counterclockwise rotation preserves all pixels at the correct coordinates");
    check(image_reset(&image) && image_transform(&image, ROTATE_RIGHT, 0) &&
          match_transform(&image, 2, 3, (const int[]){3, 0, 4, 1, 5, 2}),
          "Clockwise rotation swaps dimensions and preserves pixel order");
    check(image_reset(&image) && image_transform(&image, FLIP_HORIZONTAL, 0) &&
          match_transform(&image, 3, 2, (const int[]){2, 1, 0, 5, 4, 3}),
          "Horizontal flip reflects each row");
    check(image_reset(&image) && image_transform(&image, FLIP_VERTICAL, 0) &&
          match_transform(&image, 3, 2, (const int[]){3, 4, 5, 0, 1, 2}),
          "Vertical flip reflects row order");
    check(image_reset(&image) && image_transform(&image, CENTER_CROP, 33) &&
          match_transform(&image, 1, 1, (const int[]){1}),
          "Center crop selects the intended pixel from an asymmetric image");
    check(image_reset(&image) && image_transform(&image, RESIZE, 200) &&
          match_transform(&image, 6, 4, (const int[]){
              0, 0, 1, 1, 2, 2, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 3, 3, 4, 4, 5, 5}),
          "Nearest-neighbor resize preserves the source pixel blocks");

    check(image_load(&image, input) && !image_is_dirty(&image) &&
          image_transform(&image, ROTATE_RIGHT, 0) && image_is_dirty(&image) &&
          image_undo(&image) && !image_is_dirty(&image) && pixels_match(image.working, fixture) &&
          image_redo(&image) && image.working->w == 2 && image.working->h == 3,
          "Undo and redo restore pixels, dimensions and dirty state");

    image_mark_saved(&image);
    check(!image_is_dirty(&image) && image_apply(&image, FILTER_SEPIA, 0) &&
          image_is_dirty(&image) && image_undo(&image) && !image_is_dirty(&image),
          "Undo returns directly to the saved revision");
    check(image_apply(&image, FILTER_INVERT, 0) && !image_can_redo(&image),
          "Applying a new edit after undo discards the redo branch");
    check(image_reset(&image) && pixels_match(image.working, fixture) &&
          image_undo(&image) && image.working->w == 2 && image.working->h == 3,
          "Reset is reversible even after a dimension change");

    check(!image_transform(&image, RESIZE, 999) && image.working->w == 2 && image.working->h == 3,
          "Invalid geometry leaves history and pixels available");
    for (int i = 0; i < 25; ++i) {
        if (!image_apply(&image, FILTER_INVERT, 0)) {
            break;
        }
    }
    unsigned undos = 0;
    while (image_undo(&image)) {
        ++undos;
    }
    check(undos == IMAGE_HISTORY_LIMIT - 1 && pixels_match(image.original, fixture),
          "Bounded history evicts old edits while preserving original pixels");
    check(image_load(&image, input) && !image_can_undo(&image) && !image_can_redo(&image) &&
          image.edits == 0 && !image_is_dirty(&image), "Opening a new image clears edit history");
    image_clear(&image);
}

static void check_selection(const char *input)
{
    Image image = {0};
    SDL_Rect region = {1, 0, 1, 2};
    const int settings[] = {0, 0, 35, 170, 0, 128, 175, 3};
    const char *cases[] = {
        "Selected grayscale", "Selected invert", "Selected brightness", "Selected contrast",
        "Selected sepia", "Selected threshold", "Selected saturation", "Selected posterize"
    };
    for (int filter = 0; filter < FILTER_COUNT; ++filter) {
        Uint8 expected[HEIGHT][ROW_BYTES];
        reference(expected, (Filter)filter, settings[filter]);
        for (int y = 0; y < HEIGHT; ++y) {
            memcpy(expected[y], fixture[y], 3);
            memcpy(expected[y] + 6, fixture[y] + 6, 3);
        }
        bool ok = image_load(&image, input) && image_select(&image, region) &&
                  image_apply(&image, (Filter)filter, settings[filter]);
        SDL_Rect active = image_selection(&image);
        check(ok && pixels_match(image.working, expected) && pixels_match(image.original, fixture) &&
              SDL_RectEquals(&active, &region), cases[filter]);
    }

    bool ok = image_load(&image, input) && !image_crop_selection(&image) &&
              image_select(&image, region);
    check(ok && !image_is_dirty(&image) && !image_can_undo(&image),
          "Selection alone leaves edit history and saved state intact");
    check(!image_select(&image, (SDL_Rect){2,0,2,1}) &&
          !image_select(&image, (SDL_Rect){0,0,0,1}) &&
          !image_select(&image, (SDL_Rect){-1,0,1,1}) && image_selection(&image).x == 1,
          "Invalid or empty bounds preserve the active selection");
    check(image_crop_selection(&image) && match_transform(&image, 1, 2, (const int[]){1,4}) &&
          image_selection(&image).w == 0, "Crop copies an off-center column exactly and clears its outline");
    ok = image_undo(&image);
    SDL_Rect active = image_selection(&image);
    check(ok && SDL_RectEquals(&active, &region) && pixels_match(image.working, fixture) &&
          !image_is_dirty(&image), "Undo crop restores pixels, exact rectangle and saved revision");
    check(image_redo(&image) && image_selection(&image).w == 0 && image.working->w == 1,
          "Redo crop restores cropped dimensions and selection state");
    ok = image_undo(&image);
    image_deselect(&image);
    Uint8 expected[HEIGHT][ROW_BYTES];
    reference(expected, FILTER_INVERT, 0);
    check(ok && image_apply(&image, FILTER_INVERT, 0) && pixels_match(image.working, expected) &&
          !image_can_redo(&image), "Clear selection restores whole-image filtering on a new history branch");
    check(image_reset(&image) && image_select(&image, (SDL_Rect){2,1,1,1}) &&
          image_crop_selection(&image) && match_transform(&image, 1, 1, (const int[]){5}),
          "A one-pixel selection at the bottom right exports the correct pixel");
    check(image_undo(&image) && image_transform(&image, ROTATE_RIGHT, 0) &&
          !image_selection(&image).w && image_undo(&image) && image_selection(&image).x == 2,
          "Geometry clears stale bounds and undo recovers the previous rectangle");
    check(image_load(&image, input) && !image_selection(&image).w && !image_can_undo(&image),
          "Opening another BMP starts without a selection");
    image_clear(&image);
}

int main(void)
{
    const char *input = "odd-width-input.bmp";
    const char *output = "odd-width-export.bmp";
    const char *invalid = "invalid-bmp-input.bmp";
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return 1;
    }

    Image image = {0};
    Image opened = {0};
    check(!image_save(&image, output) && !image_apply(&image, FILTER_INVERT, 0),
          "Reject editing and saving before an image is open");
    bool input_ready = make_fixture(input) && image_load(&image, input);
    check(input_ready && pixels_match(image.original, fixture) &&
          pixels_match(image.working, fixture), "Open 3 x 2 BMP with expected RGB order and row orientation");

    if (input_ready) {
        check(image.working->pitch > ROW_BYTES, "Odd-width input exercises row padding");
        check_filter(&image, FILTER_INVERT, 0, "Invert every channel on both rows");
        check_filter(&image, FILTER_GRAYSCALE, 0, "Grayscale averages RGB and truncates the remainder");
        check_filter(&image, FILTER_BRIGHTNESS, 30, "Positive brightness clips at 255");
        check_filter(&image, FILTER_BRIGHTNESS, -30, "Negative brightness clips at 0");
        check_filter(&image, FILTER_CONTRAST, 200, "Double contrast clips and preserves midpoint 128");
        check_filter(&image, FILTER_CONTRAST, 100, "Contrast at 100 percent preserves all fixture pixels");
        check_filter(&image, FILTER_CONTRAST, 0, "Zero contrast maps every channel to 128");
        check(image_reset(&image) && image_apply(&image, FILTER_INVERT, 0) &&
              image_apply(&image, FILTER_INVERT, 0) && pixels_match(image.working, fixture) && image.edits == 2,
              "Two inversion passes restore every fixture pixel");
        check(image_reset(&image) && !image_apply(&image, FILTER_CONTRAST, 201) &&
              pixels_match(image.working, fixture) && image.edits == 0,
              "Reject invalid settings without changing the image");

        Uint8 expected[HEIGHT][ROW_BYTES];
        reference(expected, FILTER_GRAYSCALE, 0);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < ROW_BYTES; ++x) {
                expected[y][x] = clamp(expected[y][x] + 35);
            }
        }
        check(image_apply(&image, FILTER_GRAYSCALE, 0) &&
              image_apply(&image, FILTER_BRIGHTNESS, 35) &&
              pixels_match(image.working, expected) && image.edits == 2,
              "Grayscale then brightness apply in order to the working image");
        check(image_save(&image, output) && image_load(&opened, output) &&
              pixels_match(opened.working, expected), "Export edited file and reopen with exact expected pixels");
        check(image_load(&opened, input) && pixels_match(opened.working, fixture) && opened.edits == 0,
              "Reopening the original file restores its pixels and starts a new session");
        FILE *bad = fopen(invalid, "wb");
        if (bad) {
            fputs("This is not a BMP", bad);
            fclose(bad);
        }
        check(bad && !image_load(&image, invalid) && pixels_match(image.working, expected),
              "Invalid BMP leaves the active edit intact");
        check(!image_save(&image, "invalid-path/edited.bmp") && pixels_match(image.working, expected),
              "Failed save leaves the active edit usable");
        check(image_reset(&image) && image.edits == 0 && pixels_match(image.working, fixture),
              "Reset restores original pixels and clears the edit count");
    }
    check_channel_range();
    if (input_ready) {
        check_v2(input);
        check_selection(input);
    }

    image_clear(&image);
    image_clear(&opened);
    SDL_Quit();
    printf("\n%d passed, %d failed\n", passed, failed);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
