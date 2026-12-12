
#include "../include/wordlist_split.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

static void test_threshold_methods(const struct Image *img)
{
    struct Image *normalized =
        image_normalize_background(img, 15);

    struct Image *adaptive =
        image_binarize_adaptive(img, 31, 8);

    if (adaptive) {
        image_save(adaptive, "adaptive.png");
        image_free(adaptive);
    }

    if (!normalized)
        return;

    image_save(normalized, "normalized.png");

    int threshold = automatic_threshold_calculator(normalized);

    struct Image *otsu = image_binarize(normalized, threshold);

    struct Image *combined =
        image_binarize_adaptive(normalized, 31, 8);

    if (otsu) {
        image_save(otsu, "normalized_otsu.png");
        image_free(otsu);
    }

    if (combined) {
        image_save(combined, "normalized_adaptive.png");
        image_free(combined);
    }

    image_free(normalized);
}

/* Creates a directory if it does not already exist. */
static int create_directory(const char *path)
{
    if (mkdir(path, 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "Cannot create directory: %s\n", path);
        return -1;
    }

    return 0;
}

/* Saves an intermediate image in the output directory. */
static int save_step(const struct Image *img,
        const char *out_dir, const char *name)
{
    char path[512];

    int n = snprintf(path, sizeof(path), "%s/%s", out_dir, name);

    if (n < 0 || (size_t)n >= sizeof(path))
        return -1;

    if (!img || image_save(img, path) != 0) {
        fprintf(stderr, "Cannot save %s\n", path);
        return -1;
    }

    printf("Saved: %s\n", path);

    return 0;
}

/* Executes the preprocessing pipeline. */
static struct Image *preprocess(const char *path,
        const char *out_dir)
{
    struct Image *img = NULL;
    struct Image *denoised = NULL;
    struct Image *enhanced = NULL;
    struct Image *binary = NULL;
    struct Image *deskewed = NULL;

    /* Step 1: Load and convert to grayscale. */
    printf("\n[1] Loading image\n");

    img = image_load(path);

    if (!img || save_step(img, out_dir, "01_grayscale.png") != 0)
        goto end;

    /* Step 2: Noise reduction. 
    printf("\n[2] Noise reduction\n");

    denoised = image_denoise(img);

    if (!denoised
            || save_step(denoised, out_dir, "02_denoised.png") != 0)
        goto end;
    */
    /* Step 3: Contrast enhancement. */
    printf("\n[3] Contrast enhancement\n");

    enhanced = image_enhance_contrast(img);

    if (!enhanced
            || save_step(enhanced, out_dir, "03_contrast.png") != 0)
        goto end;

    /* Step 4: Otsu threshold and binarization. */
    printf("\n[4] Binarization\n");

    test_threshold_methods(enhanced);

    int threshold = automatic_threshold_calculator(enhanced);

    printf("Otsu threshold: %d\n", threshold);

    binary = image_binarize(enhanced, threshold);

    if (!binary
            || save_step(binary, out_dir, "04_binary.png") != 0)
        goto end;

    /* Step 5: Skew detection and correction. */
    printf("\n[5] Skew correction\n");

    double angle = image_detect_skew(binary);

    printf("Detected skew: %.2f degrees\n", angle);

    deskewed = image_rotate(binary, angle);

    if (!deskewed
            || save_step(deskewed, out_dir, "05_deskewed.png") != 0) {
        image_free(deskewed);
        deskewed = NULL;
    }

end:
    image_free(img);
    image_free(denoised);
    image_free(enhanced);
    image_free(binary);

    return deskewed;
}

/* Tests grid and word list extraction for one orientation. */
static int test_orientation(const struct Image *img,
        int angle, const char *out_dir)
{
    char path[512];

    int n = snprintf(path, sizeof(path),
            "%s/rotation_%03d", out_dir, angle);

    if (n < 0 || (size_t)n >= sizeof(path))
        return -1;

    printf("\n========================================\n");
    printf("Testing orientation: %d degrees\n", angle);
    printf("========================================\n");

    if (create_directory(path) != 0)
        return -1;

    /* Rotate the deskewed image. */
    struct Image *rotated = image_rotate(img, angle);

    if (!rotated)
        return -1;

    int ret = -1;

    if (save_step(rotated, path, "rotated.png") != 0)
        goto end;

    /* Locate the grid. */
    struct GridBox grid;

    printf("\nLocating grid...\n");

    if (grid_locate(rotated, &grid) != 0) {
        fprintf(stderr, "Grid localization failed\n");
        goto end;
    }

    printf("Grid at (%d,%d), size %dx%d\n",
            grid.x, grid.y, grid.w, grid.h);

    /* Extract grid letters. */
    int rows = 0;
    int cols = 0;

    printf("\nExtracting grid letters...\n");

    int grid_ret = grid_split(rotated, &grid, path, &rows, &cols);

    if (grid_ret == 0) {
        printf("Grid: %d rows, %d columns\n", rows, cols);
        printf("Grid letters: %d\n", rows * cols);
    } else {
        fprintf(stderr, "Grid extraction failed\n");
    }

    /* Locate and extract the word list. */
    struct WordList result = {0};

    printf("\nExtracting word list...\n");

    int list_ret = wordlist_split(rotated, &grid, path, &result);

    if (list_ret == 0) {
        printf("Word list at (%d,%d), size %dx%d\n",
                result.box.x, result.box.y,
                result.box.w, result.box.h);

        printf("Words found: %d\n", result.word_count);

        int total = 0;

        for (int i = 0; i < result.word_count; i++) {
            printf("Word %02d: %d letters\n",
                    i, result.letter_counts[i]);

            total += result.letter_counts[i];
        }

        printf("Total word list letters: %d\n", total);
    } else {
        fprintf(stderr, "Word list extraction failed\n");
    }

    wordlist_free(&result);

    if (grid_ret == 0 && list_ret == 0)
        ret = 0;

end:
    image_free(rotated);

    return ret;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s image out_dir\n", argv[0]);
        return 1;
    }

    if (create_directory(argv[2]) != 0)
        return 1;

    /* Execute preprocessing once. */
    struct Image *img = preprocess(argv[1], argv[2]);

    if (!img) {
        fprintf(stderr, "Preprocessing failed\n");
        return 1;
    }

    /* Test the four possible orientations. */
    int results[4];

    for (int i = 0; i < 4; i++) {
        results[i] = test_orientation(img, i * 90, argv[2]);
    }

    image_free(img);

    /* Display a summary of all four tests. */
    printf("\n========================================\n");
    printf("FINAL RESULTS\n");
    printf("========================================\n");

    int successes = 0;

    for (int i = 0; i < 4; i++) {
        printf("Rotation %3d degrees: %s\n",
                i * 90, results[i] == 0 ? "SUCCESS" : "FAILURE");

        if (results[i] == 0)
            successes++;
    }

    printf("\n%d/4 orientations successfully processed\n", successes);

    return successes > 0 ? 0 : 1;
}
