#include "../include/wordlist_split.h"

#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>

#define MIN_COMPONENT_AREA 5
#define LETTER_PAD 4

struct Component {
    struct GridBox box;
    size_t id;
};

struct Components {
    struct Component *items;
    size_t count;
    size_t capacity;
    size_t *labels;
};

static int valid_box(const struct Image *img, const struct GridBox *box)
{
    return img && img->pixels && box && img->width > 0 && img->height > 0
        && box->x >= 0 && box->y >= 0 && box->w > 0 && box->h > 0
        && box->x <= img->width - box->w
        && box->y <= img->height - box->h;
}

static int inside_box(const struct GridBox *box, int x, int y)
{
    return x >= box->x && x < box->x + box->w
        && y >= box->y && y < box->y + box->h;
}

/* Expand a rectangle to include a pixel. */
static void include_pixel(struct GridBox *box, int x, int y)
{
    int right = box->x + box->w - 1;
    int bottom = box->y + box->h - 1;
    if (x < box->x) box->x = x;
    if (y < box->y) box->y = y;
    if (x > right) right = x;
    if (y > bottom) bottom = y;
    box->w = right - box->x + 1;
    box->h = bottom - box->y + 1;
}

static void components_free(struct Components *cs)
{
    free(cs->items);
    free(cs->labels);
    *cs = (struct Components){0};
}

static int append_component(struct Components *cs, struct Component c)
{
    if (cs->count == cs->capacity) {
        if (cs->capacity > SIZE_MAX / 2 / sizeof(c))
            return -1;
        size_t capacity = cs->capacity ? cs->capacity * 2 : 32;
        struct Component *items = realloc(cs->items,
                capacity * sizeof(c));
        if (!items) return -1;
        cs->items = items;
        cs->capacity = capacity;
    }
    cs->items[cs->count++] = c;
    return 0;
}

/* Label one component using an iterative 8-connected flood fill. */
static size_t flood_fill(const struct Image *img,
        const struct GridBox *grid, size_t *labels, size_t *stack,
        size_t start, struct Component *c)
{
    size_t width = (size_t)img->width;
    size_t top = 0;
    size_t area = 0;
    stack[top++] = start;
    labels[start] = c->id;

    while (top > 0) {
        size_t p = stack[--top];
        int x = (int)(p % width);
        int y = (int)(p / width);
        area++;
        include_pixel(&c->box, x, y);

        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                int nx = x + dx;
                int ny = y + dy;
                if (nx < 0 || nx >= img->width || ny < 0
                        || ny >= img->height || inside_box(grid, nx, ny))
                    continue;
                size_t q = (size_t)ny * width + (size_t)nx;
                if (labels[q] == 0 && img->pixels[q] == 0) {
                    labels[q] = c->id;
                    stack[top++] = q;
                }
            }
        }
    }
    return area;
}

/* Keep components large enough to be potential letters. */
static int collect_components(const struct Image *img,
        const struct GridBox *grid, struct Components *cs)
{
    if (!valid_box(img, grid)) return -1;
    size_t width = (size_t)img->width;
    if (width > SIZE_MAX / (size_t)img->height) return -1;
    size_t size = width * (size_t)img->height;
    if (size > SIZE_MAX / sizeof(size_t)) return -1;

    cs->labels = calloc(size, sizeof(size_t));
    size_t *stack = malloc(size * sizeof(size_t));
    if (!cs->labels || !stack) {
        free(stack);
        components_free(cs);
        return -1;
    }

    for (size_t p = 0; p < size; p++) {
        int x = (int)(p % width);
        int y = (int)(p / width);
        if (cs->labels[p] || img->pixels[p] != 0
                || inside_box(grid, x, y))
            continue;
        struct Component c = {{x, y, 1, 1}, p + 1};
        size_t area = flood_fill(img, grid, cs->labels, stack, p, &c);
        if (area >= MIN_COMPONENT_AREA && append_component(cs, c) != 0) {
            free(stack);
            components_free(cs);
            return -1;
        }
    }
    free(stack);
    if (cs->count == 0) {
        components_free(cs);
        return -1;
    }
    return 0;
}

/* Find a low-density boundary between two plausible letter regions. */
static int find_split_position(const int *projection, int w, int h)
{
    int best = -1;
    double best_score = 1e30;
    int min_width = (int)ceil(0.15 * h);
    if (min_width < 2) min_width = 2;

    for (int x = min_width; x <= w - min_width; x++) {
        int ink = projection[x - 1] + projection[x];
        if (ink > 0.4 * h) continue;
        int left = x;
        int right = w - x;
        int smaller = left < right ? left : right;
        if (smaller > 1.2 * h) continue;
        double score = ink / (2.0 * h)
            + 0.15 * fabs(smaller / (double)h - 0.7);
        if (score < best_score) {
            best_score = score;
            best = x;
        }
    }
    return best;
}

/* Find the tight bounds of a component within a column interval. */
static size_t part_bounds(const struct Image *img, const size_t *labels,
        struct Component c, int start, int end, struct GridBox *box)
{
    size_t area = 0;
    for (int y = c.box.y; y < c.box.y + c.box.h; y++) {
        for (int x = start; x < end; x++) {
            if (labels[(size_t)y * img->width + x] != c.id) continue;
            if (area == 0) *box = (struct GridBox){x, y, 1, 1};
            else include_pixel(box, x, y);
            area++;
        }
    }
    return area;
}

/* Split wide components without deleting any original ink pixels. */
static int split_wide_components(const struct Image *img,
        struct Components *cs)
{
    for (size_t i = 0; i < cs->count;) {
        struct Component c = cs->items[i];
        int w = c.box.w;
        int h = c.box.h;
        if (w <= 1.2 * h) {
            i++;
            continue;
        }
        int *projection = calloc((size_t)w, sizeof(int));
        if (!projection) return -1;
        for (int y = c.box.y; y < c.box.y + h; y++) {
            for (int x = 0; x < w; x++) {
                size_t p = (size_t)y * img->width + c.box.x + x;
                if (cs->labels[p] == c.id) projection[x]++;
            }
        }
        int cut = find_split_position(projection, w, h);
        free(projection);
        if (cut < 0) {
            i++;
            continue;
        }
        int boundary = c.box.x + cut;
        struct Component left = c;
        struct Component right = c;
        size_t a = part_bounds(img, cs->labels, c, c.box.x,
                boundary, &left.box);
        size_t b = part_bounds(img, cs->labels, c, boundary,
                c.box.x + w, &right.box);
        if (a < MIN_COMPONENT_AREA || b < MIN_COMPONENT_AREA
                || left.box.h < 0.6 * h || right.box.h < 0.6 * h) {
            i++;
            continue;
        }
        /* A pixel index plus one is a unique label for the new part. */
        right.id = 0;
        for (int y = right.box.y; y < right.box.y + right.box.h; y++) {
            for (int x = right.box.x; x < right.box.x + right.box.w; x++) {
                size_t p = (size_t)y * img->width + x;
                if (cs->labels[p] != c.id) continue;
                if (!right.id) right.id = p + 1;
                cs->labels[p] = right.id;
            }
        }
        if (append_component(cs, right) != 0) return -1;
        cs->items[i] = left;
        /* Recheck the left part; the appended right part is checked later. */
    }
    return 0;
}

static struct GridBox list_bounds(const struct Components *cs)
{
    struct GridBox box = cs->items[0].box;
    for (size_t i = 1; i < cs->count; i++) {
        struct GridBox b = cs->items[i].box;
        include_pixel(&box, b.x, b.y);
        include_pixel(&box, b.x + b.w - 1, b.y + b.h - 1);
    }
    return box;
}

int wordlist_locate(const struct Image *img,
        const struct GridBox *grid, struct GridBox *box)
{
    struct Components cs = {0};
    if (!box || collect_components(img, grid, &cs) != 0) return -1;
    *box = list_bounds(&cs);
    components_free(&cs);
    return 0;
}

/* Sort by vertical center, then horizontal position. */
static int compare_y(const void *a, const void *b)
{
    const struct Component *ca = a;
    const struct Component *cb = b;
    double ya = ca->box.y + ca->box.h / 2.0;
    double yb = cb->box.y + cb->box.h / 2.0;
    if (ya != yb) return (ya > yb) - (ya < yb);
    return (ca->box.x > cb->box.x) - (ca->box.x < cb->box.x);
}

/* Sort the letters of one word from left to right. */
static int compare_x(const void *a, const void *b)
{
    const struct Component *ca = a;
    const struct Component *cb = b;
    double xa = ca->box.x + ca->box.w / 2.0;
    double xb = cb->box.x + cb->box.w / 2.0;
    return (xa > xb) - (xa < xb);
}

/* Require at least half the shorter letter's height to overlap. */
static int same_row(struct GridBox a, struct GridBox b)
{
    int top = a.y > b.y ? a.y : b.y;
    int ae = a.y + a.h;
    int be = b.y + b.h;
    int bottom = ae < be ? ae : be;
    int shorter = a.h < b.h ? a.h : b.h;
    return bottom - top >= (shorter + 1) / 2;
}

/* Normalize only pixels carrying this component's label. */
static void make_letter(const struct Image *img, const size_t *labels,
        const struct Component *c, struct Image *out)
{
    struct GridBox b = c->box;
    int side = b.w > b.h ? b.w : b.h;
    int inner = LETTER_SIZE - 2 * LETTER_PAD;
    double scale = (double)side / inner;
    double ox = b.x - (side - b.w) / 2.0;
    double oy = b.y - (side - b.h) / 2.0;
    memset(out->pixels, 255, LETTER_SIZE * LETTER_SIZE);

    for (int y = 0; y < inner; y++) {
        for (int x = 0; x < inner; x++) {
            double ya = oy + y * scale;
            double xa = ox + x * scale;
            int r0 = (int)floor(ya);
            int r1 = (int)ceil(ya + scale);
            int c0 = (int)floor(xa);
            int c1 = (int)ceil(xa + scale);
            if (r1 <= r0) r1 = r0 + 1;
            if (c1 <= c0) c1 = c0 + 1;
            size_t ink = 0;
            size_t total = 0;
            for (int r = r0; r < r1; r++) {
                for (int col = c0; col < c1; col++) {
                    total++;
                    if (inside_box(&b, col, r)
                            && labels[(size_t)r * img->width + col] == c->id)
                        ink++;
                }
            }
            out->pixels[(y + LETTER_PAD) * LETTER_SIZE + x + LETTER_PAD]
                = 255 - (unsigned char)(255.0 * ink / total);
        }
    }
}

/* Save a clean list image containing only retained components. */
static int save_list(const struct Image *img, const struct Components *cs,
        struct GridBox box, const char *dir)
{
    struct Image *list = image_crop(img, box.x, box.y, box.w, box.h);
    if (!list) return -1;
    memset(list->pixels, 255, (size_t)box.w * box.h);
    for (size_t i = 0; i < cs->count; i++) {
        struct Component c = cs->items[i];
        for (int y = c.box.y; y < c.box.y + c.box.h; y++) {
            for (int x = c.box.x; x < c.box.x + c.box.w; x++) {
                if (cs->labels[(size_t)y * img->width + x] == c.id)
                    list->pixels[(size_t)(y - box.y) * box.w + x - box.x]
                        = 0;
            }
        }
    }
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/wordlist.png", dir);
    int ret = -1;
    if (n >= 0 && (size_t)n < sizeof(path)) ret = image_save(list, path);
    image_free(list);
    return ret;
}

void wordlist_free(struct WordList *result)
{
    if (!result) return;
    free(result->letter_counts);
    *result = (struct WordList){0};
}

int wordlist_split(const struct Image *img, const struct GridBox *grid,
        const char *out_dir, struct WordList *result)
{
    if (!result) return -1;
    *result = (struct WordList){0};
    struct Components cs = {0};
    if (!out_dir || collect_components(img, grid, &cs) != 0) return -1;
    int ret = -1;
    if (split_wide_components(img, &cs) != 0) goto end;
    if (cs.count > INT32_MAX) goto end;
    result->box = list_bounds(&cs);
    result->letter_counts = calloc(cs.count, sizeof(int));
    if (!result->letter_counts) goto end;
    if (mkdir(out_dir, 0755) != 0 && errno != EEXIST) goto end;
    if (save_list(img, &cs, result->box, out_dir) != 0) goto end;

    qsort(cs.items, cs.count, sizeof(*cs.items), compare_y);
    unsigned char pixels[LETTER_SIZE * LETTER_SIZE];
    struct Image letter = {LETTER_SIZE, LETTER_SIZE, pixels};
    size_t start = 0;
    while (start < cs.count) {
        size_t stop = start + 1;
        struct GridBox anchor = cs.items[start].box;
        while (stop < cs.count && same_row(anchor, cs.items[stop].box))
            stop++;
        qsort(cs.items + start, stop - start, sizeof(*cs.items), compare_x);
        int word = result->word_count;
        for (size_t i = start; i < stop; i++) {
            char path[512];
            make_letter(img, cs.labels, &cs.items[i], &letter);
            int n = snprintf(path, sizeof(path), "%s/word_%02d_letter_%02d.png",
                    out_dir, word, (int)(i - start));
            if (n < 0 || (size_t)n >= sizeof(path)
                    || image_save(&letter, path) != 0)
                goto end;
        }
        result->letter_counts[word] = (int)(stop - start);
        result->word_count++;
        start = stop;
    }
    ret = 0;
end:
    components_free(&cs);
    if (ret != 0) wordlist_free(result);
    return ret;
}
