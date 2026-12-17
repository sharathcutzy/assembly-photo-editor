#include "image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed;
static int failed;

static const Uint8 fixture[18] = {
    0,64,255, 90,150,60, 128,96,250,
    12,245,32, 255,0,11, 126,129,127
};

// These fixed RGB answers were calculated independently from the tiny fixture.
static const Uint8 effect_answers[EFFECT_COUNT][18] = {
    {51,116,135, 92,110,144, 133,104,153, 72,139,80, 111,117,100, 151,95,121},
    {0,0,255, 0,255,0, 168,9,255, 0,255,0, 255,0,0, 0,255,120},
    {102,255,255, 113,255,255, 40,87,255, 231,255,202, 255,255,186, 131,162,7},
    {255,64,0, 254,193,0, 164,107,195, 255,64,0, 254,193,0, 164,107,195},
    {0,66,255, 90,156,51, 128,99,249, 12,255,21, 255,0,0, 126,134,121}
};

static const Uint8 preset_answers[PRESET_COUNT][18] = {
    {94,82,61, 165,145,111, 175,154,117, 206,181,139, 100,87,65, 176,155,119},
    {101,101,101, 93,93,93, 165,165,165, 88,88,88, 78,78,78, 127,127,127},
    {0,40,255, 82,174,36, 115,67,255, 0,255,0, 255,0,0, 126,129,127}
};

static void check(bool ok, const char *name)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", name);
    if (ok) {
        ++passed;
    } else {
        ++failed;
    }
}

static bool same_pixels(const SDL_Surface *surface, int width, int height, const Uint8 *rgb)
{
    if (!surface || surface->w != width || surface->h != height) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        if (memcmp((Uint8 *)surface->pixels + (size_t)y * surface->pitch,
                   rgb + (size_t)y * width * 3, (size_t)width * 3)) {
            return false;
        }
    }
    return true;
}

static bool write_fixture(const char *path, int width, int height, const Uint8 *rgb)
{
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24, SDL_PIXELFORMAT_RGB24);
    if (!surface) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        memcpy((Uint8 *)surface->pixels + (size_t)y * surface->pitch,
               rgb + (size_t)y * width * 3, (size_t)width * 3);
    }
    bool ok = SDL_SaveBMP(surface, path) == 0;
    SDL_FreeSurface(surface);
    return ok;
}

static void check_operations(const char *path)
{
    Image image = {0};
    const char *effect_names[] = {"Box blur", "Sharpen", "Edges", "Emboss", "Auto contrast"};
    const char *preset_names[] = {"Vintage", "Mono", "Vivid"};
    SDL_Rect region = {1, 0, 1, 2};
    for (int operation = 0; operation < EFFECT_COUNT + PRESET_COUNT; ++operation) {
        bool effect = operation < EFFECT_COUNT;
        int index = effect ? operation : operation - EFFECT_COUNT;
        const Uint8 *answer = effect ? effect_answers[index] : preset_answers[index];
        const char *name = effect ? effect_names[index] : preset_names[index];
        for (int selected = 0; selected < 2; ++selected) {
            Uint8 expected[18];
            memcpy(expected, selected ? fixture : answer, sizeof(expected));
            if (selected) {
                memcpy(expected + 3, answer + 3, 3);
                memcpy(expected + 12, answer + 12, 3);
                if (effect && index == EFFECT_AUTO_CONTRAST) {
                    memcpy(expected + 3, (const Uint8[]){0, 255, 255}, 3);
                    memcpy(expected + 12, (const Uint8[]){255, 0, 0}, 3);
                }
            }
            bool ok = image_load(&image, path);
            if (selected) {
                ok = ok && image_select(&image, region);
            }
            ok = ok && (effect ? image_effect(&image, (Effect)index) : image_preset(&image, (Preset)index));
            SDL_Rect active = image_selection(&image);
            SDL_Rect wanted = selected ? region : (SDL_Rect){0};
            ok = ok && same_pixels(image.working, 3, 2, expected) &&
                 same_pixels(image.original, 3, 2, fixture) && SDL_RectEquals(&active, &wanted) &&
                 image.edits == 1 && image.count == 2 && image_is_dirty(&image);
            ok = ok && image_undo(&image) && same_pixels(image.working, 3, 2, fixture) &&
                 !image_can_undo(&image) && !image_is_dirty(&image) && image_redo(&image) &&
                 same_pixels(image.working, 3, 2, expected);
            char label[160];
            snprintf(label, sizeof(label), "%s %s matches fixed pixels with one undo and redo",
                     selected ? "Selected" : "Full image", name);
            check(ok, label);
        }
    }

    bool ok = image_load(&image, path) && image_select(&image, region);
    SDL_Surface *before = image.working;
    check(ok && !image_effect(&image, (Effect)-1) && !image_effect(&image, EFFECT_COUNT) &&
          !image_preset(&image, (Preset)-1) && !image_preset(&image, PRESET_COUNT) &&
          image.working == before && image.count == 1 && image_selection(&image).x == 1 &&
          !image_is_dirty(&image), "Invalid effect and preset preserve pixels, history and selection");
    image_clear(&image);
}

int main(void)
{
    SDL_SetMainReady();
    if (SDL_Init(0) != 0) {
        fprintf(stderr, "%s\n", SDL_GetError());
        return EXIT_FAILURE;
    }
    Image image = {0};
    check(!image_effect(&image, EFFECT_BLUR) && !image_preset(&image, PRESET_VINTAGE),
          "Effects and presets reject an unopened image");
    const char *fixture_path = "effect-fixture.bmp";
    bool ready = write_fixture(fixture_path, 3, 2, fixture);
    check(ready, "Create asymmetric odd-width effect fixture");
    if (ready) {
        check_operations(fixture_path);
    }

    const Uint8 constant_channel[] = {10,50,255, 20,50,128, 30,50,0};
    const Uint8 normalized[] = {0,50,255, 127,50,128, 255,50,0};
    check(write_fixture(fixture_path, 3, 1, constant_channel) && image_load(&image, fixture_path) &&
          image_effect(&image, EFFECT_AUTO_CONTRAST) && same_pixels(image.working, 3, 1, normalized),
          "Auto contrast preserves a constant channel and normalizes each other channel independently");

    const Uint8 single[] = {10,100,240};
    const Uint8 flat_edges[] = {0,0,0};
    const Uint8 flat_emboss[] = {128,128,128};
    for (int effect = 0; effect < EFFECT_COUNT; ++effect) {
        const Uint8 *answer = single;
        if (effect == EFFECT_EDGES) {
            answer = flat_edges;
        } else if (effect == EFFECT_EMBOSS) {
            answer = flat_emboss;
        }
        char label[100];
        snprintf(label, sizeof(label), "Effect %d handles a 1 x 1 image with clamped borders", effect);
        check(write_fixture(fixture_path, 1, 1, single) && image_load(&image, fixture_path) &&
              image_effect(&image, (Effect)effect) && same_pixels(image.working, 1, 1, answer), label);
    }
    image_clear(&image);
    remove(fixture_path);
    SDL_Quit();
    printf("\n%d effect checks passed, %d failed\n", passed, failed);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
