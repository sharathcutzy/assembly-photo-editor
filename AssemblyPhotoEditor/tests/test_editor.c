#include "image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 3, HEIGHT = 2, ROW_BYTES = WIDTH * 3 };

static const Uint8 fixture[HEIGHT][ROW_BYTES] = {
    {0, 64, 255, 90, 150, 60, 128, 96, 250},
    {12, 245, 32, 255, 0, 11, 126, 129, 127}
};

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
    Image image = {0};
    image.working = SDL_CreateRGBSurfaceWithFormat(0, VALUES, 1, 24, SDL_PIXELFORMAT_RGB24);
    if (!image.working) {
        check(false, "Allocate exhaustive channel test surface");
        return;
    }

    const Filter filters[] = {FILTER_BRIGHTNESS, FILTER_CONTRAST};
    const int first[] = {-255, 0};
    const int last[] = {255, 200};
    const char *label[] = {
        "Brightness matches C for all 256 values at all 511 offsets",
        "Contrast matches C for all 256 values at all 201 factors"
    };
    for (size_t f = 0; f < 2; ++f) {
        bool matches = true;
        Uint8 *pixels = image.working->pixels;
        for (int setting = first[f]; matches && setting <= last[f]; ++setting) {
            for (int x = 0; x < VALUES * 3; ++x) {
                pixels[x] = (Uint8)(x / 3);
            }
            matches = image_apply(&image, filters[f], setting);
            for (int x = 0; matches && x < VALUES * 3; ++x) {
                int channel = x / 3;
                int expected = f == 0 ? channel + setting : 128 + (channel - 128) * setting / 100;
                matches = pixels[x] == clamp(expected);
            }
        }
        check(matches, label[f]);
    }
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

    image_clear(&image);
    image_clear(&opened);
    SDL_Quit();
    printf("\n%d passed, %d failed\n", passed, failed);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
