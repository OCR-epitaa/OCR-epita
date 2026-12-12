#include "../include/grid_split.h"

#include <sys/stat.h>
#include <sys/types.h>

#define LETTER_PAD 4
#define LINE_RATIO 0.6
#define CELL_MARGIN_DIV 8
#define MIN_CELLS 5

/* a rectangle, the corners x1 and y1 are included */
struct Box {
    int x0;
    int y0;
    int x1;
    int y1;
};

/* in a binarized image the ink is black (0) */
static int is_ink(const struct Image *img, int row, int col) {
    return img->pixels[row * img->width + col] == 0;
}

/* the grid lines are one big blob of ink: its bounding box is the grid
   returns a box with x1 < x0 if there is no ink at all */
static struct Box find_grid(const struct Image *bin) {
    int width = bin->width;
    int height = bin->height;
    int size = width * height;
    struct Box best = {0, 0, -1, -1};
    long best_area = 0;
    unsigned char *seen = calloc(size, 1);
    int *stack = malloc(size * sizeof(int));
    if (!seen || !stack) {
        free(seen);
        free(stack);
        return best;
    }
    for (int start = 0; start < size; start++) {
        if (bin->pixels[start] != 0 || seen[start]) {
            continue;
        }
        /* flood fill of the blob that contains start */
        struct Box cur = {start % width, start / width, start % width,
            start / width};
        int top = 0;
        stack[top++] = start;
        seen[start] = 1;
        while (top > 0) {
            int p = stack[--top];
            int row = p / width;
            int col = p % width;
            if (col < cur.x0) cur.x0 = col;
            if (col > cur.x1) cur.x1 = col;
            if (row < cur.y0) cur.y0 = row;
            if (row > cur.y1) cur.y1 = row;
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nr = row + dr;
                    int nc = col + dc;
                    if (nr < 0 || nr >= height || nc < 0 || nc >= width) {
                        continue;
                    }
                    int q = nr * width + nc;
                    if (bin->pixels[q] == 0 && !seen[q]) {
                        seen[q] = 1;
                        stack[top++] = q;
                    }
                }
            }
        }
        long area = (long)(cur.x1 - cur.x0 + 1) * (cur.y1 - cur.y0 + 1);
        if (area > best_area) {
            best_area = area;
            best = cur;
        }
    }
    free(seen);
    free(stack);
    return best;
}

/* proj_col[col] = ink pixels in column col, proj_row[row] = same for a row */
static void compute_projections(const struct Image *img, int *proj_col,
        int *proj_row) {
    for (int col = 0; col < img->width; col++) {
        proj_col[col] = 0;
    }
    for (int row = 0; row < img->height; row++) {
        proj_row[row] = 0;
    }
    for (int row = 0; row < img->height; row++) {
        for (int col = 0; col < img->width; col++) {
            if (is_ink(img, row, col)) {
                proj_row[row]++;
                proj_col[col]++;
            }
        }
    }
}

/* finds the lines of the grid: runs of values >= thresh in proj
   pos gets the middle of each run, the return value is the number of runs */
static int find_lines(const int *proj, int n, int thresh, int *pos) {
    int count = 0;
    int i = 0;
    while (i < n) {
        if (proj[i] < thresh) {
            i++;
            continue;
        }
        int start = i;
        while (i < n && proj[i] >= thresh) {
            i++;
        }
        pos[count++] = (start + i - 1) / 2;
    }
    return count;
}

/* smallest box around the ink inside region, returns 0 if there is none */
static int ink_box(const struct Image *img, struct Box region,
        struct Box *res) {
    int found = 0;
    for (int row = region.y0; row <= region.y1; row++) {
        for (int col = region.x0; col <= region.x1; col++) {
            if (!is_ink(img, row, col)) {
                continue;
            }
            if (!found) {
                res->x0 = col;
                res->x1 = col;
                res->y0 = row;
                res->y1 = row;
                found = 1;
            }
            if (col < res->x0) res->x0 = col;
            if (col > res->x1) res->x1 = col;
            if (row < res->y0) res->y0 = row;
            if (row > res->y1) res->y1 = row;
        }
    }
    return found;
}

/* draws the letter in the middle of out (a LETTER_SIZE square), ink is black
   the aspect ratio is kept, each output pixel is the mean of the ink below */
static void make_letter(const struct Image *img, struct Box b,
        struct Image *out) {
    int bw = b.x1 - b.x0 + 1;
    int bh = b.y1 - b.y0 + 1;
    int side = bw > bh ? bw : bh;
    int inner = LETTER_SIZE - 2 * LETTER_PAD;
    double scale = (double)side / inner;
    double origin_x = b.x0 - (side - bw) / 2.0;
    double origin_y = b.y0 - (side - bh) / 2.0;
    for (int i = 0; i < LETTER_SIZE; i++) {
        for (int j = 0; j < LETTER_SIZE; j++) {
            out->pixels[i * LETTER_SIZE + j] = 255;
            int u = i - LETTER_PAD;
            int v = j - LETTER_PAD;
            if (u < 0 || u >= inner || v < 0 || v >= inner) {
                continue;
            }
            double ya = origin_y + u * scale;
            double xa = origin_x + v * scale;
            int r0 = (int)floor(ya);
            int r1 = (int)ceil(ya + scale);
            int c0 = (int)floor(xa);
            int c1 = (int)ceil(xa + scale);
            if (r1 <= r0) r1 = r0 + 1;
            if (c1 <= c0) c1 = c0 + 1;
            int ink = 0;
            int total = 0;
            for (int row = r0; row < r1; row++) {
                for (int col = c0; col < c1; col++) {
                    total++;
                    /* only the pixels inside the box belong to the letter */
                    if (row >= b.y0 && row <= b.y1 && col >= b.x0
                            && col <= b.x1) {
                        ink += is_ink(img, row, col);
                    }
                }
            }
            out->pixels[i * LETTER_SIZE + j] = 255 - 255 * ink / total;
        }
    }
}

/* an empty LETTER_SIZE x LETTER_SIZE image, free it with image_free */
static struct Image *letter_new(void) {
    struct Image *letter = malloc(sizeof(struct Image));
    if (!letter) {
        return NULL;
    }
    letter->width = LETTER_SIZE;
    letter->height = LETTER_SIZE;
    letter->pixels = malloc(LETTER_SIZE * LETTER_SIZE);
    if (!letter->pixels) {
        free(letter);
        return NULL;
    }
    return letter;
}

/* cuts every cell of the grid and saves its letter as out_dir/cell_RR_CC.png
   pos_row and pos_col are the lines of the grid, one more than the cells */
static int extract_letters(const struct Image *grid, const int *pos_row,
        int nb_rows, const int *pos_col, int nb_cols, const char *out_dir) {
    struct Image *letter = letter_new();
    if (!letter) {
        return -1;
    }
    char path[512];
    int ret = 0;
    for (int r = 0; r < nb_rows; r++) {
        for (int c = 0; c < nb_cols; c++) {
            int margin_y = (pos_row[r + 1] - pos_row[r]) / CELL_MARGIN_DIV;
            int margin_x = (pos_col[c + 1] - pos_col[c]) / CELL_MARGIN_DIV;
            if (margin_y < 2) margin_y = 2;
            if (margin_x < 2) margin_x = 2;
            /* the margin removes what is left of the lines of the grid */
            struct Box region = {pos_col[c] + margin_x, pos_row[r] + margin_y,
                pos_col[c + 1] - margin_x, pos_row[r + 1] - margin_y};
            struct Box b;
            if (ink_box(grid, region, &b)) {
                make_letter(grid, b, letter);
            } else {
                /* empty cell: white image */
                memset(letter->pixels, 255, LETTER_SIZE * LETTER_SIZE);
            }
            snprintf(path, sizeof(path), "%s/cell_%02d_%02d.png", out_dir, r,
                    c);
            if (image_save(letter, path) != 0) {
                fprintf(stderr, "cannot save %s\n", path);
                ret = -1;
            }
        }
    }
    image_free(letter);
    return ret;
}

/* position of the grid in a binarized image, -1 if there is no ink at all */
static int locate_in(const struct Image *bin, struct GridBox *box) {
    struct Box b = find_grid(bin);
    if (b.x1 <= b.x0 || b.y1 <= b.y0) {
        fprintf(stderr, "no grid found\n");
        return -1;
    }
    box->x = b.x0;
    box->y = b.y0;
    box->w = b.x1 - b.x0 + 1;
    box->h = b.y1 - b.y0 + 1;
    return 0;
}

int grid_locate(const struct Image *img, struct GridBox *box) {
    int threshold = automatic_threshold_calculator(img);
    struct Image *bin = image_binarize(img, threshold);
    if (!bin) {
        return -1;
    }
    int ret = locate_in(bin, box);
    image_free(bin);
    return ret;
}

int grid_split(const struct Image *img, const struct GridBox *box,
        const char *out_dir, int *rows, int *cols) {
    int ret = -1;
    struct Image *bin = NULL;
    struct Image *grid = NULL;
    int *proj_col = NULL;
    int *proj_row = NULL;
    int *pos_col = NULL;
    int *pos_row = NULL;
    struct GridBox found;

    bin = image_binarize(img, automatic_threshold_calculator(img));
    if (!bin) {
        return -1;
    }
    if (!box) {
        if (locate_in(bin, &found) != 0) {
            goto end;
        }
        box = &found;
    }
    if (box->x < 0 || box->y < 0 || box->w <= 0 || box->h <= 0
            || box->x > img->width - box->w || box->y > img->height - box->h) {
        fprintf(stderr, "the grid box is outside the image\n");
        goto end;
    }
    int gw = box->w;
    int gh = box->h;
    grid = image_crop(bin, box->x, box->y, gw, gh);
    proj_col = calloc(gw, sizeof(int));
    proj_row = calloc(gh, sizeof(int));
    pos_col = malloc(gw * sizeof(int));
    pos_row = malloc(gh * sizeof(int));
    if (!grid || !proj_col || !proj_row || !pos_col || !pos_row) {
        fprintf(stderr, "out of memory\n");
        goto end;
    }
    mkdir(out_dir, 0755);
    char path[512];
    snprintf(path, sizeof(path), "%s/grid.png", out_dir);
    image_save(grid, path);

    /* a line of the grid is a column (or row) that is mostly ink */
    compute_projections(grid, proj_col, proj_row);
    int nb_cols = find_lines(proj_col, gw, (int)(gh * LINE_RATIO), pos_col);
    int nb_rows = find_lines(proj_row, gh, (int)(gw * LINE_RATIO), pos_row);
    nb_cols--;
    nb_rows--;
    if (nb_cols < MIN_CELLS || nb_rows < MIN_CELLS) {
        fprintf(stderr, "grid not recognized: %d rows, %d columns\n",
                nb_rows, nb_cols);
        goto end;
    }
    if (rows) *rows = nb_rows;
    if (cols) *cols = nb_cols;
    ret = extract_letters(grid, pos_row, nb_rows, pos_col, nb_cols, out_dir);

end:
    image_free(bin);
    image_free(grid);
    free(proj_col);
    free(proj_row);
    free(pos_col);
    free(pos_row);
    return ret;
}
