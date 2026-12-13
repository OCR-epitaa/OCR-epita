#include "../include/pipeline.h"

#include <stdarg.h>

/* gap around each letter in the montage of the LETTERS step */
#define GAP 4
#define TILE (LETTER_SIZE + GAP)
#define MONTAGE_BACKGROUND 160
/* adaptive threshold: size of the neighborhood (odd), and how much darker
   than its neighborhood a pixel must be to become ink */
#define ADAPTIVE_WINDOW 31
#define ADAPTIVE_CONSTANT 8

static const char *const NAMES[STEP_COUNT] = {
    "Grayscale", "Cleaned", "Black and white", "Rotated", "Detection",
    "Letters", "Recognized", "Solved"
};

const char *pipeline_step_name(int step) {
    if (step < 0 || step >= STEP_COUNT) {
        return "";
    }
    return NAMES[step];
}

/* writes the info line of a step, printf style */
static void say(struct PipelineResult *r, int step, const char *format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(r->info[step], sizeof(r->info[step]), format, args);
    va_end(args);
}

/* a new image with the same pixels */
static struct Image *copy(const struct Image *img) {
    return image_crop(img, 0, 0, img->width, img->height);
}

/* frees old and returns new_img, to chain filters */
static struct Image *replace(struct Image *old, struct Image *new_img) {
    image_free(old);
    return new_img;
}

/* ---- the steps: each returns 0 on success, -1 on failure ---- */

/* 1. loads the file, already converted to shades of gray */
static int step_gray(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    struct Image *img = image_load(o->path);
    if (!img) {
        say(r, STEP_GRAY, "cannot load %s", o->path);
        return -1;
    }
    r->images[STEP_GRAY] = img;
    say(r, STEP_GRAY, "%d x %d pixels", img->width, img->height);
    return 0;
}

/* 2. applies the filters the user ticked, on a copy */
static int step_cleaned(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    struct Image *img = copy(r->images[STEP_GRAY]);
    if (img && o->denoise) {
        img = replace(img, image_denoise(img));
    }
    if (img && o->contrast) {
        img = replace(img, image_enhance_contrast(img));
    }
    if (!img) {
        return -1;
    }
    r->images[STEP_CLEANED] = img;
    say(r, STEP_CLEANED, "%s",
            o->denoise && o->contrast ? "noise reduction + contrast"
            : o->denoise ? "noise reduction"
            : o->contrast ? "contrast" : "no filter");
    return 0;
}

/* 3. black and white, with the method chosen in the interface.
   Adaptive: each pixel is compared with the average of the pixels around
   it, not with one value for the whole image. A single Otsu threshold
   erased the light gray grid of the level 2 images, because the dark noise
   took the "ink" side. Global (Otsu): one threshold for the whole image,
   faster and cleaner on evenly lit images. */
static int step_binary(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    const struct Image *src = r->images[STEP_CLEANED];
    if (o->binarization == BINARIZE_OTSU) {
        int threshold = automatic_threshold_calculator(src);
        if (threshold < 0) {
            return -1;
        }
        r->images[STEP_BINARY] = image_binarize(src, threshold);
        if (!r->images[STEP_BINARY]) {
            return -1;
        }
        say(r, STEP_BINARY, "global threshold (Otsu), value %d", threshold);
        return 0;
    }
    r->images[STEP_BINARY] = image_binarize_adaptive(src, ADAPTIVE_WINDOW,
            ADAPTIVE_CONSTANT);
    if (!r->images[STEP_BINARY]) {
        return -1;
    }
    say(r, STEP_BINARY, "adaptive threshold, %d x %d window",
            ADAPTIVE_WINDOW, ADAPTIVE_WINDOW);
    return 0;
}

/* 4. rotates the black and white image. It is not binarized again: the
   white corners added by the rotation would move the Otsu threshold and
   turn some background into ink. Every later step uses this image. */
static int step_rotated(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    r->angle = o->auto_deskew ? image_detect_skew(r->images[STEP_BINARY])
        : o->angle;
    r->images[STEP_ROTATED] = image_rotate(r->images[STEP_BINARY], r->angle);
    if (!r->images[STEP_ROTATED]) {
        return -1;
    }
    say(r, STEP_ROTATED, "%.1f degrees (%s)", r->angle,
            o->auto_deskew ? "detected" : "manual");
    return 0;
}

/* 5. finds the grid, then the word list outside of it */
static int step_detection(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    (void)o;
    if (grid_locate(r->images[STEP_ROTATED], &r->grid_box) != 0) {
        say(r, STEP_DETECTION, "no grid found");
        return -1;
    }
    if (wordlist_locate(r->images[STEP_ROTATED], &r->grid_box,
                &r->list_box) != 0) {
        say(r, STEP_DETECTION, "no word list found");
        return -1;
    }
    r->images[STEP_DETECTION] = copy(r->images[STEP_ROTATED]);
    if (!r->images[STEP_DETECTION]) {
        return -1;
    }
    say(r, STEP_DETECTION, "grid in red, word list in blue");
    return 0;
}

/* a w x h image filled with value */
static struct Image *image_filled(int w, int h, unsigned char value) {
    struct Image *img = malloc(sizeof(struct Image));
    if (!img) {
        return NULL;
    }
    img->width = w;
    img->height = h;
    img->pixels = malloc((size_t)w * h);
    if (!img->pixels) {
        free(img);
        return NULL;
    }
    memset(img->pixels, value, (size_t)w * h);
    return img;
}

/* copies the letter image path into dst, top-left corner at (x, y) */
static int paste(struct Image *dst, const char *path, int x, int y) {
    struct Image *src = image_load(path);
    if (!src) {
        return -1;
    }
    for (int i = 0; i < src->height && i < LETTER_SIZE; i++) {
        for (int j = 0; j < src->width && j < LETTER_SIZE; j++) {
            dst->pixels[(size_t)(y + i) * dst->width + x + j] =
                src->pixels[(size_t)i * src->width + j];
        }
    }
    image_free(src);
    return 0;
}

/* one image with every letter that was cut: the grid cells as a grid,
   an empty line, then one line per word */
static struct Image *montage(const char *dir,
        const struct PipelineResult *r) {
    int longest = 0;
    for (int w = 0; w < r->list.word_count; w++) {
        if (r->list.letter_counts[w] > longest) {
            longest = r->list.letter_counts[w];
        }
    }
    int cols = r->cols > longest ? r->cols : longest;
    int lines = r->rows + 1 + r->list.word_count;
    struct Image *img = image_filled(GAP + cols * TILE, GAP + lines * TILE,
            MONTAGE_BACKGROUND);
    if (!img) {
        return NULL;
    }
    char path[512];
    int ok = 1;
    for (int row = 0; ok && row < r->rows; row++) {
        for (int col = 0; ok && col < r->cols; col++) {
            snprintf(path, sizeof(path), "%s/cell_%02d_%02d.png", dir, row,
                    col);
            ok = paste(img, path, GAP + col * TILE, GAP + row * TILE) == 0;
        }
    }
    for (int w = 0; ok && w < r->list.word_count; w++) {
        int y = GAP + (r->rows + 1 + w) * TILE;
        for (int l = 0; ok && l < r->list.letter_counts[w]; l++) {
            snprintf(path, sizeof(path), "%s/word_%02d_letter_%02d.png", dir,
                    w, l);
            ok = paste(img, path, GAP + l * TILE, y) == 0;
        }
    }
    if (!ok) {
        image_free(img);
        return NULL;
    }
    return img;
}

/* 6. saves every letter in out_dir and builds the montage */
static int step_letters(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    if (grid_split(r->images[STEP_ROTATED], &r->grid_box, o->out_dir,
                &r->rows, &r->cols) != 0) {
        say(r, STEP_LETTERS, "cannot cut the grid into cells");
        return -1;
    }
    if (wordlist_split(r->images[STEP_ROTATED], &r->grid_box, o->out_dir,
                &r->list) != 0) {
        say(r, STEP_LETTERS, "cannot cut the word list into letters");
        return -1;
    }
    r->images[STEP_LETTERS] = montage(o->out_dir, r);
    if (!r->images[STEP_LETTERS]) {
        say(r, STEP_LETTERS, "cannot read the letters back from %s",
                o->out_dir);
        return -1;
    }
    say(r, STEP_LETTERS, "%d x %d cells, %d words", r->rows, r->cols,
            r->list.word_count);
    return 0;
}

/* 7. reads every letter with the network */
static int step_recognized(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    if (!o->net) {
        say(r, STEP_RECOGNIZED, "no trained network (weights.bin)");
        return -1;
    }
    if (grid_build(o->out_dir, r->rows, r->cols, o->net, &r->grid) != 0) {
        say(r, STEP_RECOGNIZED, "cannot read the grid letters");
        return -1;
    }
    if (words_build(o->out_dir, r->list.word_count, r->list.letter_counts,
                o->net, &r->words) != 0) {
        say(r, STEP_RECOGNIZED, "cannot read the word letters");
        return -1;
    }
    int unknown = 0;
    for (int i = 0; i < r->rows * r->cols; i++) {
        unknown += r->grid.cells[i] == '?';
    }
    say(r, STEP_RECOGNIZED, "%zu words, %d unreadable letters in the grid",
            r->words.count, unknown);
    return 0;
}

/* 8. looks for every word in the grid */
static int step_solved(const struct PipelineOptions *o,
        struct PipelineResult *r) {
    (void)o;
    /* calloc(0) may return NULL, so always ask for at least one */
    r->matches = calloc(r->words.count + 1, sizeof(struct Match));
    if (!r->matches) {
        return -1;
    }
    size_t found = 0;
    for (size_t i = 0; i < r->words.count; i++) {
        found += grid_find(&r->grid, r->words.list[i], &r->matches[i]);
    }
    say(r, STEP_SOLVED, "%zu of %zu words found", found, r->words.count);
    return 0;
}

/* the steps in order: pipeline_run calls them one after the other */
typedef int (*step_function)(const struct PipelineOptions *,
        struct PipelineResult *);

static const step_function STEPS[STEP_COUNT] = {
    step_gray, step_cleaned, step_binary, step_rotated, step_detection,
    step_letters, step_recognized, step_solved
};

int pipeline_run(const struct PipelineOptions *opt,
        struct PipelineResult *r) {
    memset(r, 0, sizeof(*r));
    for (int step = 0; step < STEP_COUNT; step++) {
        if (STEPS[step](opt, r) != 0) {
            /* a step that failed without a reason ran out of memory */
            if (r->info[step][0] == '\0') {
                say(r, step, "out of memory");
            }
            break;
        }
        r->done = step + 1;
    }
    return r->done;
}

void pipeline_free(struct PipelineResult *r) {
    for (int step = 0; step < STEP_COUNT; step++) {
        image_free(r->images[step]);
    }
    wordlist_free(&r->list);
    grid_free(&r->grid);
    words_free(&r->words);
    free(r->matches);
    memset(r, 0, sizeof(*r));
}
