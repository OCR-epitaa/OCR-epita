
#include "../include/wordlist_split.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

#define LETTER_PAD 4

/* Checks whether a rectangle is valid and inside the image. */
static int valid_box(const struct Image *img,
        const struct GridBox *box)
{
    return img && img->pixels && box
        && img->width > 0 && img->height > 0
        && box->x >= 0 && box->y >= 0
        && box->w > 0 && box->h > 0
        && box->x <= img->width - box->w
        && box->y <= img->height - box->h;
}

/* Checks whether a pixel belongs to the specified rectangle. */
static int inside_box(const struct GridBox *box, int x, int y)
{
    return x >= box->x && x < box->x + box->w
        && y >= box->y && y < box->y + box->h;
}

/* Finds the bounding box of all ink outside the grid. */
int wordlist_locate(const struct Image *img,
        const struct GridBox *grid, struct GridBox *box)
{
    if (!box || !valid_box(img, grid))
        return -1;

    int min_x = img->width;
    int min_y = img->height;
    int max_x = -1;
    int max_y = -1;

    for (int y = 0; y < img->height; y++) {
        for (int x = 0; x < img->width; x++) {
            if (inside_box(grid, x, y))
                continue;

            if (img->pixels[(size_t)y * img->width + x] != 0)
                continue;

            if (x < min_x)
                min_x = x;
            if (x > max_x)
                max_x = x;
            if (y < min_y)
                min_y = y;
            if (y > max_y)
                max_y = y;
        }
    }

    if (max_x < min_x || max_y < min_y)
        return -1;

    box->x = min_x;
    box->y = min_y;
    box->w = max_x - min_x + 1;
    box->h = max_y - min_y + 1;

    return 0;
}

/* Counts the black pixels on each row. */
static void horizontal_projection(const struct Image *img,
        int *projection)
{
    for (int y = 0; y < img->height; y++) {
        projection[y] = 0;

        for (int x = 0; x < img->width; x++) {
            if (img->pixels[(size_t)y * img->width + x] == 0)
                projection[y]++;
        }
    }
}

/* Counts the black pixels in each column of a word. */
static void vertical_projection(const struct Image *img,
        int y0, int y1, int *projection)
{
    for (int x = 0; x < img->width; x++) {
        projection[x] = 0;

        for (int y = y0; y < y1; y++) {
            if (img->pixels[(size_t)y * img->width + x] == 0)
                projection[x]++;
        }
    }
}

/*
 * Finds the next consecutive run of nonempty rows or columns.
 * The start is included and the end is excluded.
 */
static int next_run(const int *projection, int length,
        int *cursor, int *start, int *end)
{
    while (*cursor < length && projection[*cursor] == 0)
        (*cursor)++;

    if (*cursor == length)
        return 0;

    *start = *cursor;

    while (*cursor < length && projection[*cursor] > 0)
        (*cursor)++;

    *end = *cursor;

    return 1;
}

/* Counts the number of consecutive nonempty runs. */
static int count_runs(const int *projection, int length)
{
    int cursor = 0;
    int start;
    int end;
    int count = 0;

    while (next_run(projection, length, &cursor, &start, &end))
        count++;

    return count;
}

/* Reduces a letter rectangle to its actual ink boundaries. */
static int trim_letter(const struct Image *img,
        struct GridBox *box)
{
    int min_x = box->x + box->w;
    int min_y = box->y + box->h;
    int max_x = -1;
    int max_y = -1;

    for (int y = box->y; y < box->y + box->h; y++) {
        for (int x = box->x; x < box->x + box->w; x++) {
            if (img->pixels[(size_t)y * img->width + x] != 0)
                continue;

            if (x < min_x)
                min_x = x;
            if (x > max_x)
                max_x = x;
            if (y < min_y)
                min_y = y;
            if (y > max_y)
                max_y = y;
        }
    }

    if (max_x < min_x || max_y < min_y)
        return -1;

    box->x = min_x;
    box->y = min_y;
    box->w = max_x - min_x + 1;
    box->h = max_y - min_y + 1;

    return 0;
}

/*
 * Normalizes a letter using the same method as grid_split.c.
 * Preserves aspect ratio and averages the source pixels.
 */
static void make_letter(const struct Image *img,
        const struct GridBox *box, struct Image *out)
{
    int side = box->w > box->h ? box->w : box->h;
    int inner = LETTER_SIZE - 2 * LETTER_PAD;

    double scale = (double)side / inner;
    double origin_x = box->x - (side - box->w) / 2.0;
    double origin_y = box->y - (side - box->h) / 2.0;

    memset(out->pixels, 255, LETTER_SIZE * LETTER_SIZE);

    for (int y = 0; y < inner; y++) {
        for (int x = 0; x < inner; x++) {
            double ya = origin_y + y * scale;
            double xa = origin_x + x * scale;

            int r0 = (int)floor(ya);
            int r1 = (int)ceil(ya + scale);
            int c0 = (int)floor(xa);
            int c1 = (int)ceil(xa + scale);

            if (r1 <= r0)
                r1 = r0 + 1;
            if (c1 <= c0)
                c1 = c0 + 1;

            int ink = 0;
            int total = 0;

            for (int r = r0; r < r1; r++) {
                for (int c = c0; c < c1; c++) {
                    total++;

                    if (inside_box(box, c, r)
                            && img->pixels[(size_t)r
                                * img->width + c] == 0)
                        ink++;
                }
            }

            int index = (y + LETTER_PAD) * LETTER_SIZE
                + x + LETTER_PAD;

            out->pixels[index] = 255 - 255 * ink / total;
        }
    }
}

/* Extracts and saves every letter belonging to one word. */
static int extract_word(const struct Image *img,
        int y0, int y1, int word_index, const char *out_dir,
        int *projection, struct Image *letter)
{
    vertical_projection(img, y0, y1, projection);

    int cursor = 0;
    int x0;
    int x1;
    int count = 0;
    char path[512];

    while (next_run(projection, img->width,
                &cursor, &x0, &x1)) {
        struct GridBox box = {
            x0, y0, x1 - x0, y1 - y0
        };

        if (trim_letter(img, &box) != 0)
            return -1;

        make_letter(img, &box, letter);

        int n = snprintf(path, sizeof(path),
                "%s/word_%02d_letter_%02d.png",
                out_dir, word_index, count);

        if (n < 0 || (size_t)n >= sizeof(path))
            return -1;

        if (image_save(letter, path) != 0)
            return -1;

        count++;
    }

    return count;
}

/* Removes any grid pixels remaining inside the cropped list. */
static void mask_grid(struct Image *img,
        const struct GridBox *list, const struct GridBox *grid)
{
    for (int y = 0; y < img->height; y++) {
        for (int x = 0; x < img->width; x++) {
            if (inside_box(grid, x + list->x, y + list->y))
                img->pixels[(size_t)y * img->width + x] = 255;
        }
    }
}

/* Releases the word list metadata. */
void wordlist_free(struct WordList *result)
{
    if (!result)
        return;

    free(result->letter_counts);
    result->letter_counts = NULL;
    result->word_count = 0;
    result->box = (struct GridBox){0, 0, 0, 0};
}

/* Locates the list, separates its words and extracts its letters. */
int wordlist_split(const struct Image *img,
        const struct GridBox *grid, const char *out_dir,
        struct WordList *result)
{
    if (!result)
        return -1;

    *result = (struct WordList){0};

    if (!out_dir || wordlist_locate(img, grid, &result->box) != 0)
        return -1;

    int ret = -1;
    struct GridBox box = result->box;

    struct Image *list = image_crop(img, box.x, box.y,
            box.w, box.h);

    int *rows = NULL;
    int *cols = NULL;

    unsigned char pixels[LETTER_SIZE * LETTER_SIZE];
    struct Image letter = {LETTER_SIZE, LETTER_SIZE, pixels};

    if (!list)
        goto end;

    mask_grid(list, &box, grid);

    rows = malloc((size_t)list->height * sizeof(int));
    cols = malloc((size_t)list->width * sizeof(int));

    if (!rows || !cols)
        goto end;

    horizontal_projection(list, rows);

    result->word_count = count_runs(rows, list->height);

    if (result->word_count == 0)
        goto end;

    result->letter_counts = calloc(
            (size_t)result->word_count, sizeof(int));

    if (!result->letter_counts)
        goto end;

    if (mkdir(out_dir, 0755) != 0 && errno != EEXIST)
        goto end;

    char path[512];
    int n = snprintf(path, sizeof(path),
            "%s/wordlist.png", out_dir);

    if (n < 0 || (size_t)n >= sizeof(path))
        goto end;

    if (image_save(list, path) != 0)
        goto end;

    int cursor = 0;
    int y0;
    int y1;
    int word = 0;

    while (next_run(rows, list->height, &cursor, &y0, &y1)) {
        int count = extract_word(list, y0, y1, word,
                out_dir, cols, &letter);

        if (count <= 0)
            goto end;

        result->letter_counts[word] = count;
        word++;
    }

    ret = 0;

end:
    image_free(list);
    free(rows);
    free(cols);

    if (ret != 0)
        wordlist_free(result);

    return ret;
}
