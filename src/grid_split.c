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

/* the number of letters above which the lattice search is not tried */
#define MAX_LETTERS 4000
/* a gap between two lines can be filled if it is at most this many pitches */
#define MAX_HOLE 6

/* a blob is a group of touching ink pixels, here as its bounding box */
static int box_w(struct Box b) {
    return b.x1 - b.x0 + 1;
}

static int box_h(struct Box b) {
    return b.y1 - b.y0 + 1;
}

static double center_x(struct Box b) {
    return (b.x0 + b.x1) / 2.0;
}

static double center_y(struct Box b) {
    return (b.y0 + b.y1) / 2.0;
}

static int cmp_int(const void *a, const void *b) {
    return *(const int *)a - *(const int *)b;
}

static int cmp_double(const void *a, const void *b) {
    double d = *(const double *)a - *(const double *)b;
    return (d > 0) - (d < 0);
}

static int cmp_box_x(const void *a, const void *b) {
    return ((const struct Box *)a)->x0 - ((const struct Box *)b)->x0;
}

/* finds the blobs of ink inside region (pixels touching by a side or a
   corner are in the same blob), returns their number, or -1 if there is not
   enough memory. region must be inside the image. */
static int find_blobs(const struct Image *bin, struct Box region,
        struct Box **out) {
    int width = bin->width;
    int size = width * bin->height;
    int count = 0;
    int cap = 64;
    struct Box *blobs = malloc(cap * sizeof(struct Box));
    unsigned char *seen = calloc(size, 1);
    int *stack = malloc(size * sizeof(int));
    if (!blobs || !seen || !stack) {
        free(blobs);
        free(seen);
        free(stack);
        return -1;
    }
    for (int srow = region.y0; srow <= region.y1; srow++) {
        for (int scol = region.x0; scol <= region.x1; scol++) {
            int start = srow * width + scol;
            if (bin->pixels[start] != 0 || seen[start]) {
                continue;
            }
            /* flood fill of the blob that contains start */
            struct Box cur = {scol, srow, scol, srow};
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
                        if (nr < region.y0 || nr > region.y1
                                || nc < region.x0 || nc > region.x1) {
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
            if (count == cap) {
                cap *= 2;
                struct Box *tmp = realloc(blobs, cap * sizeof(struct Box));
                if (!tmp) {
                    free(blobs);
                    free(seen);
                    free(stack);
                    return -1;
                }
                blobs = tmp;
            }
            blobs[count++] = cur;
        }
    }
    free(seen);
    free(stack);
    *out = blobs;
    return count;
}

/* the grid lines are one big blob of ink: its bounding box is the grid
   returns a box with x1 < x0 if there is no ink at all */
static struct Box find_grid(const struct Image *bin) {
    struct Box whole = {0, 0, bin->width - 1, bin->height - 1};
    struct Box best = {0, 0, -1, -1};
    struct Box *blobs = NULL;
    int n = find_blobs(bin, whole, &blobs);
    long best_area = 0;
    for (int i = 0; i < n; i++) {
        long area = (long)box_w(blobs[i]) * box_h(blobs[i]);
        if (area > best_area) {
            best_area = area;
            best = blobs[i];
        }
    }
    if (n > 0) {
        free(blobs);
    }
    return best;
}

static int find_root(int *parent, int i) {
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

/* glues together the blobs that are closer than tol pixels (the pieces of a
   broken letter), the blobs are sorted by x0 and the result replaces them.
   Returns the new number of blobs, or -1 if there is not enough memory. */
static int merge_blobs(struct Box *blobs, int n, int tol) {
    int *parent = malloc(n * sizeof(int));
    if (!parent) {
        return -1;
    }
    qsort(blobs, n, sizeof(struct Box), cmp_box_x);
    for (int i = 0; i < n; i++) {
        parent[i] = i;
    }
    for (int i = 0; i < n; i++) {
        /* the blobs are sorted by x0: after the first one that starts too
           far on the right, none can touch blob i */
        for (int j = i + 1; j < n && blobs[j].x0 <= blobs[i].x1 + tol; j++) {
            if (blobs[j].y0 <= blobs[i].y1 + tol
                    && blobs[i].y0 <= blobs[j].y1 + tol) {
                parent[find_root(parent, j)] = find_root(parent, i);
            }
        }
    }
    for (int i = 0; i < n; i++) {
        int r = find_root(parent, i);
        if (r == i) {
            continue;
        }
        if (blobs[i].x0 < blobs[r].x0) blobs[r].x0 = blobs[i].x0;
        if (blobs[i].x1 > blobs[r].x1) blobs[r].x1 = blobs[i].x1;
        if (blobs[i].y0 < blobs[r].y0) blobs[r].y0 = blobs[i].y0;
        if (blobs[i].y1 > blobs[r].y1) blobs[r].y1 = blobs[i].y1;
        blobs[i].x1 = blobs[i].x0 - 1; /* marks blob i as merged */
    }
    int kept = 0;
    for (int i = 0; i < n; i++) {
        if (blobs[i].x1 >= blobs[i].x0) {
            blobs[kept++] = blobs[i];
        }
    }
    free(parent);
    return kept;
}

/* the median height of the blobs, 0 if there is not enough memory */
static int median_height(const struct Box *blobs, int n) {
    int *h = malloc(n * sizeof(int));
    if (!h) {
        return 0;
    }
    for (int i = 0; i < n; i++) {
        h[i] = box_h(blobs[i]);
    }
    qsort(h, n, sizeof(int), cmp_int);
    int med = h[n / 2];
    free(h);
    return med;
}

/* finds the letters inside region: the blobs of ink, with the pieces of
   broken letters glued together, and without what is too small or too big
   to be a letter (noise, pictures, titles, the frame of the grid...).
   Returns their number, or -1 on error. med receives the median height. */
static int find_letters(const struct Image *bin, struct Box region,
        struct Box **out, int *med) {
    struct Box *l = NULL;
    int n = find_blobs(bin, region, &l);
    if (n <= 0) {
        return -1;
    }
    int kept = 0;
    for (int i = 0; i < n; i++) {
        if (box_w(l[i]) >= 3 || box_h(l[i]) >= 3) { /* drops the specks */
            l[kept++] = l[i];
        }
    }
    n = kept;
    int h = n > 0 ? median_height(l, n) : 0;
    if (h < 6) {
        free(l);
        return -1;
    }
    /* what is much bigger than a letter (the lines of the grid, a frame, a
       picture) is dropped now: its bounding box can cover real letters */
    kept = 0;
    for (int i = 0; i < n; i++) {
        if (2 * box_h(l[i]) <= 5 * h && 2 * box_w(l[i]) <= 5 * h) {
            l[kept++] = l[i];
        }
    }
    n = kept;
    if (n == 0) {
        free(l);
        return -1;
    }
    n = merge_blobs(l, n, h / 5 > 2 ? h / 5 : 2);
    h = n > 0 ? median_height(l, n) : 0;
    if (h < 6) {
        free(l);
        return -1;
    }
    kept = 0;
    for (int i = 0; i < n; i++) {
        int bh = box_h(l[i]);
        int bw = box_w(l[i]);
        if (5 * bh >= 3 * h && 2 * bh <= 3 * h && 5 * bw <= 9 * h) {
            l[kept++] = l[i];
        }
    }
    *out = l;
    *med = h;
    return kept;
}

/* for each letter, the distance to its nearest neighbour on the same row
   (axis 0) or on the same column (axis 1), written in out.
   Returns how many distances were found. */
static int neighbour_spacings(const struct Box *l, int n, int med, int axis,
        double *out) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        double best = -1;
        for (int j = 0; j < n; j++) {
            double dx = fabs(center_x(l[j]) - center_x(l[i]));
            double dy = fabs(center_y(l[j]) - center_y(l[i]));
            double along = axis == 0 ? dx : dy;
            double across = axis == 0 ? dy : dx;
            if (i == j || across > 0.4 * med || along < 0.5 * med) {
                continue;
            }
            if (best < 0 || along < best) {
                best = along;
            }
        }
        if (best > 0) {
            out[count++] = best;
        }
    }
    return count;
}

/* the most frequent values of v (the pitch of the grid is the most frequent
   spacing). Values are counted in bins of bin_w, and at most k candidates
   are written in out, the most frequent first. Returns how many. */
static int top_spacings(const double *v, int n, double bin_w, double *out,
        int k) {
    double max = 0;
    for (int i = 0; i < n; i++) {
        if (v[i] > max) max = v[i];
    }
    int nb = (int)(max / bin_w) + 4;
    int *hist = calloc(nb, sizeof(int));
    int *score = calloc(nb, sizeof(int));
    if (!hist || !score) {
        free(hist);
        free(score);
        return 0;
    }
    for (int i = 0; i < n; i++) {
        hist[(int)(v[i] / bin_w) + 1]++;
    }
    /* a bin counts its neighbours too, a spacing varies by a pixel or two */
    for (int b = 1; b < nb - 1; b++) {
        score[b] = hist[b - 1] + hist[b] + hist[b + 1];
    }
    int found = 0;
    while (found < k) {
        int best = 1;
        for (int b = 1; b < nb - 1; b++) {
            if (score[b] > score[best]) best = b;
        }
        if (score[best] < 3) {
            break;
        }
        double centre = (best - 1 + 0.5) * bin_w;
        double sum = 0;
        int cnt = 0;
        for (int i = 0; i < n; i++) {
            if (fabs(v[i] - centre) <= 1.5 * bin_w) {
                sum += v[i];
                cnt++;
            }
        }
        out[found++] = sum / cnt;
        for (int b = best - 2; b <= best + 2; b++) {
            if (b >= 0 && b < nb) score[b] = 0;
        }
    }
    free(hist);
    free(score);
    return found;
}

/* the letters that sit on a regular lattice of pitch px (along x) and py
   (along y): two letters are linked if they are one pitch apart on a row or
   on a column. group[i] is set to 1 for the letters of the largest set of
   linked letters, the return value is its size. */
static int lattice_group(const struct Box *l, int n, double px, double py,
        int *group) {
    int *parent = malloc(n * sizeof(int));
    int *size = calloc(n, sizeof(int));
    if (!parent || !size) {
        free(parent);
        free(size);
        return 0;
    }
    for (int i = 0; i < n; i++) {
        parent[i] = i;
    }
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            double dx = fabs(center_x(l[j]) - center_x(l[i]));
            double dy = fabs(center_y(l[j]) - center_y(l[i]));
            int on_row = dy <= 0.25 * py && fabs(dx - px) <= 0.15 * px;
            int on_col = dx <= 0.25 * px && fabs(dy - py) <= 0.15 * py;
            if (on_row || on_col) {
                parent[find_root(parent, j)] = find_root(parent, i);
            }
        }
    }
    int best = 0;
    for (int i = 0; i < n; i++) {
        int r = find_root(parent, i);
        size[r]++;
        if (size[r] > size[best]) best = r;
    }
    for (int i = 0; i < n; i++) {
        group[i] = find_root(parent, i) == best;
    }
    int res = size[best];
    free(parent);
    free(size);
    return res;
}

/* groups the values of v (sorted by this function) that are less than gap
   apart, and writes the mean of each group in out. Returns how many. */
static int cluster_centers(double *v, int n, double gap, int *out) {
    int count = 0;
    int k = 1;
    qsort(v, n, sizeof(double), cmp_double);
    double sum = v[0];
    for (int i = 1; i <= n; i++) {
        if (i == n || v[i] - v[i - 1] > gap) {
            out[count++] = (int)(sum / k + 0.5);
            if (i < n) {
                sum = v[i];
                k = 1;
            }
        } else {
            sum += v[i];
            k++;
        }
    }
    return count;
}

/* fills the holes in a sorted list of regularly spaced positions (the lines
   of a grid): if a gap is about 2, 3... times the usual spacing, the missing
   positions are added. pos has room for cap values and count are used.
   Returns the new number of positions. */
static int fill_line_holes(int *pos, int count, int cap) {
    if (count < 3) {
        return count;
    }
    int n = count - 1;
    int *diff = malloc(n * sizeof(int));
    if (!diff) {
        return count;
    }
    for (int i = 0; i < n; i++) {
        diff[i] = pos[i + 1] - pos[i];
    }
    qsort(diff, n, sizeof(int), cmp_int);
    /* the usual spacing is the median of the smaller half of the gaps, so
       that a few holes do not change it */
    int half = n / 2 > 0 ? n / 2 : 1;
    double pitch = diff[half / 2];
    free(diff);
    if (pitch < 4) {
        return count;
    }
    int extra = 0;
    for (int i = 1; i < count; i++) {
        int d = pos[i] - pos[i - 1];
        int k = (int)(d / pitch + 0.5);
        if (k >= 2 && k <= MAX_HOLE && fabs(d - k * pitch) <= 0.25 * pitch) {
            extra += k - 1;
        }
    }
    if (extra == 0 || count + extra > cap) {
        return count;
    }
    /* fills from the end, so no position is overwritten before it is read */
    int w = count + extra - 1;
    for (int i = count - 1; i >= 0; i--) {
        pos[w--] = pos[i];
        if (i == 0) {
            break;
        }
        int d = pos[i] - pos[i - 1];
        int k = (int)(d / pitch + 0.5);
        if (k >= 2 && k <= MAX_HOLE && fabs(d - k * pitch) <= 0.25 * pitch) {
            for (int t = k - 1; t >= 1; t--) {
                pos[w--] = pos[i - 1] + d * t / k;
            }
        }
    }
    return count + extra;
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
            /* stays inside the image of the grid */
            if (region.x0 < 0) region.x0 = 0;
            if (region.y0 < 0) region.y0 = 0;
            if (region.x1 >= grid->width) region.x1 = grid->width - 1;
            if (region.y1 >= grid->height) region.y1 = grid->height - 1;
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

/* adds the cell before the first line or after the last one when the line
   that closes it is missing (the border of the grid): that is the case when
   there is ink (a letter) between the first line and the start of the grid,
   or between the last line and its end. proj holds the ink of each column
   (or row), length is its size. Returns the new number of lines. */
static int fill_line_ends(int *pos, int count, const int *proj, int length,
        int cap) {
    if (count < 3 || count + 2 > cap) {
        return count;
    }
    int pitch = (pos[count - 1] - pos[0]) / (count - 1);
    if (pitch < 4) {
        return count;
    }
    long front = 0;
    long back = 0;
    /* the 3 pixels around a line are skipped, they are the line itself */
    for (int i = 0; i < pos[0] - 3; i++) {
        front += proj[i];
    }
    for (int i = pos[count - 1] + 4; i < length; i++) {
        back += proj[i];
    }
    int last = pos[count - 1];
    if (back >= 4L * pitch) {
        pos[count++] = last + pitch < length ? last + pitch : length - 1;
    }
    if (front >= 4L * pitch) {
        memmove(pos + 1, pos, count * sizeof(int));
        pos[0] = pos[1] - pitch > 0 ? pos[1] - pitch : 0;
        count++;
    }
    return count;
}

/* where the cells of the grid are. The positions of the lines are relative
   to the top-left pixel of box, and there is one more line than cells. */
struct Layout {
    struct GridBox box;
    int nb_rows;
    int nb_cols;
    int *pos_row;
    int *pos_col;
    int cap_row; /* room available in pos_row and pos_col */
    int cap_col;
};

static void layout_free(struct Layout *lay) {
    free(lay->pos_row);
    free(lay->pos_col);
    lay->pos_row = NULL;
    lay->pos_col = NULL;
}

static int layout_init(const struct Image *img, struct Layout *lay) {
    lay->cap_row = img->height + 2;
    lay->cap_col = img->width + 2;
    lay->pos_row = malloc(lay->cap_row * sizeof(int));
    lay->pos_col = malloc(lay->cap_col * sizeof(int));
    if (!lay->pos_row || !lay->pos_col) {
        layout_free(lay);
        return -1;
    }
    return 0;
}

/* finds the cells from the lines drawn in the grid: the columns and rows that
   are mostly ink. The lines that are missing in the middle are added.
   Returns 0 if at least MIN_CELLS rows and columns are found. */
static int lines_layout(const struct Image *bin, const struct GridBox *box,
        struct Layout *lay) {
    struct Image *grid = image_crop(bin, box->x, box->y, box->w, box->h);
    int *proj_col = calloc(box->w, sizeof(int));
    int *proj_row = calloc(box->h, sizeof(int));
    int ret = -1;
    if (grid && proj_col && proj_row) {
        compute_projections(grid, proj_col, proj_row);
        int nb_cols = find_lines(proj_col, box->w, (int)(box->h * LINE_RATIO),
                lay->pos_col);
        int nb_rows = find_lines(proj_row, box->h, (int)(box->w * LINE_RATIO),
                lay->pos_row);
        nb_cols = fill_line_holes(lay->pos_col, nb_cols, lay->cap_col);
        nb_rows = fill_line_holes(lay->pos_row, nb_rows, lay->cap_row);
        nb_cols = fill_line_ends(lay->pos_col, nb_cols, proj_col, box->w,
                lay->cap_col);
        nb_rows = fill_line_ends(lay->pos_row, nb_rows, proj_row, box->h,
                lay->cap_row);
        if (nb_cols - 1 >= MIN_CELLS && nb_rows - 1 >= MIN_CELLS) {
            lay->box = *box;
            lay->nb_cols = nb_cols - 1;
            lay->nb_rows = nb_rows - 1;
            ret = 0;
        }
    }
    image_free(grid);
    free(proj_col);
    free(proj_row);
    return ret;
}

/* the borders of cells whose centres are c[0..m-1]: one halfway between two
   neighbours, and half a cell outside the first and the last one. The
   borders are written in pos (m + 1 values), kept inside lo..hi. */
static void centres_to_borders(const int *c, int m, int lo, int hi, int *pos) {
    int pitch = (c[m - 1] - c[0]) / (m - 1);
    pos[0] = c[0] - pitch / 2;
    for (int k = 1; k < m; k++) {
        pos[k] = (c[k - 1] + c[k]) / 2;
    }
    pos[m] = c[m - 1] + pitch / 2;
    for (int k = 0; k <= m; k++) {
        if (pos[k] < lo) pos[k] = lo;
        if (pos[k] > hi) pos[k] = hi;
    }
}

/* finds the cells from the letters, when the grid has no lines (or too few):
   the letters of a grid sit on a regular lattice, one per cell, so the
   columns and rows of the grid are the columns and rows of that lattice.
   Only the region is searched. Returns 0 if a grid of at least MIN_CELLS
   rows and columns is found. */
static int letters_layout(const struct Image *bin, struct Box region,
        struct Layout *lay) {
    struct Box *l = NULL;
    int med = 0;
    int n = find_letters(bin, region, &l, &med);
    int ret = -1;
    if (n < MIN_CELLS * MIN_CELLS || n > MAX_LETTERS) {
        free(l);
        return -1;
    }
    int cap = n + 64;
    double *sx = malloc(n * sizeof(double));
    double *sy = malloc(n * sizeof(double));
    double *vx = malloc(n * sizeof(double));
    double *vy = malloc(n * sizeof(double));
    int *group = malloc(n * sizeof(int));
    int *cols = malloc(cap * sizeof(int));
    int *rows = malloc(cap * sizeof(int));
    int *best_cols = malloc(cap * sizeof(int));
    int *best_rows = malloc(cap * sizeof(int));
    if (!sx || !sy || !vx || !vy || !group || !cols || !rows || !best_cols
            || !best_rows) {
        goto end;
    }
    /* the pitch of the grid is the most frequent spacing between letters,
       a few candidates are tried because a word list has a spacing too */
    double cand_x[3];
    double cand_y[3];
    int nx = top_spacings(sx, neighbour_spacings(l, n, med, 0, sx),
            med / 12.0 > 1 ? med / 12.0 : 1, cand_x, 3);
    int ny = top_spacings(sy, neighbour_spacings(l, n, med, 1, sy),
            med / 12.0 > 1 ? med / 12.0 : 1, cand_y, 3);
    int best_members = 0;
    int best_nc = 0;
    int best_nr = 0;
    for (int a = 0; a < nx; a++) {
        for (int b = 0; b < ny; b++) {
            int members = lattice_group(l, n, cand_x[a], cand_y[b], group);
            if (members <= best_members) {
                continue;
            }
            int m = 0;
            for (int i = 0; i < n; i++) {
                if (group[i]) {
                    vx[m] = center_x(l[i]);
                    vy[m] = center_y(l[i]);
                    m++;
                }
            }
            int nc = cluster_centers(vx, m, 0.5 * cand_x[a], cols);
            int nr = cluster_centers(vy, m, 0.5 * cand_y[b], rows);
            /* a grid has a letter in (nearly) every cell */
            if (nc < MIN_CELLS || nr < MIN_CELLS || 10 * m < 6 * nc * nr) {
                continue;
            }
            best_members = members;
            best_nc = nc;
            best_nr = nr;
            memcpy(best_cols, cols, nc * sizeof(int));
            memcpy(best_rows, rows, nr * sizeof(int));
        }
    }
    if (best_members == 0) {
        goto end;
    }
    /* a column or a row that is missing in the middle is added */
    best_nc = fill_line_holes(best_cols, best_nc, cap);
    best_nr = fill_line_holes(best_rows, best_nr, cap);
    if (best_nc + 1 > lay->cap_col || best_nr + 1 > lay->cap_row) {
        goto end;
    }
    centres_to_borders(best_cols, best_nc, region.x0, region.x1, lay->pos_col);
    centres_to_borders(best_rows, best_nr, region.y0, region.y1, lay->pos_row);
    lay->box.x = lay->pos_col[0];
    lay->box.y = lay->pos_row[0];
    lay->box.w = lay->pos_col[best_nc] - lay->pos_col[0] + 1;
    lay->box.h = lay->pos_row[best_nr] - lay->pos_row[0] + 1;
    for (int k = best_nc; k >= 0; k--) {
        lay->pos_col[k] -= lay->box.x;
    }
    for (int k = best_nr; k >= 0; k--) {
        lay->pos_row[k] -= lay->box.y;
    }
    lay->nb_cols = best_nc;
    lay->nb_rows = best_nr;
    ret = 0;
end:
    free(l);
    free(sx);
    free(sy);
    free(vx);
    free(vy);
    free(group);
    free(cols);
    free(rows);
    free(best_cols);
    free(best_rows);
    return ret;
}

/* finds where the grid and its cells are in a binarized image. If given is
   not NULL, the grid is in that box. Otherwise the biggest blob of ink is
   taken as the grid (the lines are one blob), and if the cells cannot be
   found from the lines inside it, the letters of the whole image are used. */
static int analyse_grid(const struct Image *bin, const struct GridBox *given,
        struct Layout *lay) {
    struct GridBox box;
    struct Box region = {0, 0, bin->width - 1, bin->height - 1};
    if (given) {
        if (given->x < 0 || given->y < 0 || given->w <= 0 || given->h <= 0
                || given->x > bin->width - given->w
                || given->y > bin->height - given->h) {
            fprintf(stderr, "the grid box is outside the image\n");
            return -1;
        }
        box = *given;
        region.x0 = box.x;
        region.y0 = box.y;
        region.x1 = box.x + box.w - 1;
        region.y1 = box.y + box.h - 1;
    } else {
        struct Box b = find_grid(bin);
        if (b.x1 < b.x0) {
            fprintf(stderr, "no grid found\n");
            return -1;
        }
        box.x = b.x0;
        box.y = b.y0;
        box.w = box_w(b);
        box.h = box_h(b);
    }
    /* both ways are tried: the lines give the exact borders, but when they
       are broken the biggest blob can be only a piece of the grid, and then
       the lines describe a grid that is too small. The way that finds more
       cells is the right one. */
    struct Layout alt;
    alt.pos_row = NULL;
    alt.pos_col = NULL;
    if (layout_init(bin, &alt) != 0) {
        return -1;
    }
    int by_lines = lines_layout(bin, &box, lay) == 0;
    int by_letters = letters_layout(bin, region, &alt) == 0;
    int ret = 0;
    if (by_lines && (!by_letters
            || alt.nb_rows * alt.nb_cols <= lay->nb_rows * lay->nb_cols)) {
        ret = 0;
    } else if (by_letters) {
        lay->box = alt.box;
        lay->nb_rows = alt.nb_rows;
        lay->nb_cols = alt.nb_cols;
        memcpy(lay->pos_row, alt.pos_row, (alt.nb_rows + 1) * sizeof(int));
        memcpy(lay->pos_col, alt.pos_col, (alt.nb_cols + 1) * sizeof(int));
    } else {
        fprintf(stderr, "grid not recognized\n");
        ret = -1;
    }
    layout_free(&alt);
    return ret;
}

int grid_locate(const struct Image *img, struct GridBox *box) {
    struct Layout lay;
    int threshold = automatic_threshold_calculator(img);
    struct Image *bin = image_binarize(img, threshold);
    if (!bin) {
        return -1;
    }
    int ret = -1;
    if (layout_init(bin, &lay) == 0) {
        ret = analyse_grid(bin, NULL, &lay);
        if (ret == 0) {
            *box = lay.box;
        }
        layout_free(&lay);
    }
    image_free(bin);
    return ret;
}

int grid_split(const struct Image *img, const struct GridBox *box,
        const char *out_dir, int *rows, int *cols) {
    int ret = -1;
    struct Image *bin = NULL;
    struct Image *grid = NULL;
    struct Layout lay;
    lay.pos_row = NULL;
    lay.pos_col = NULL;

    bin = image_binarize(img, automatic_threshold_calculator(img));
    if (!bin || layout_init(bin, &lay) != 0) {
        goto end;
    }
    if (analyse_grid(bin, box, &lay) != 0) {
        goto end;
    }
    grid = image_crop(bin, lay.box.x, lay.box.y, lay.box.w, lay.box.h);
    if (!grid) {
        fprintf(stderr, "out of memory\n");
        goto end;
    }
    mkdir(out_dir, 0755);
    char path[512];
    snprintf(path, sizeof(path), "%s/grid.png", out_dir);
    image_save(grid, path);
    if (rows) *rows = lay.nb_rows;
    if (cols) *cols = lay.nb_cols;
    ret = extract_letters(grid, lay.pos_row, lay.nb_rows, lay.pos_col,
            lay.nb_cols, out_dir);

end:
    image_free(bin);
    image_free(grid);
    layout_free(&lay);
    return ret;
}
