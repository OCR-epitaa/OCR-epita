#include "../include/puzzle.h"

/* loads path and recognizes it, returns 0 if the file cannot be loaded */
static char read_letter(const char *path, const struct Network *net) {
    struct Image *img = image_load(path);
    if (!img) {
        fprintf(stderr, "cannot load %s\n", path);
        return 0;
    }
    char letter = network_predict(net, img, NULL);
    image_free(img);
    return letter;
}

int grid_build(const char *dir, int rows, int cols,
        const struct Network *net, struct Grid *out) {
    *out = (struct Grid){0, 0, NULL};
    if (!net || rows <= 0 || cols <= 0) {
        return -1;
    }
    out->cells = malloc((size_t)rows * cols);
    if (!out->cells) {
        return -1;
    }
    out->rows = rows;
    out->cols = cols;
    char path[512];
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            snprintf(path, sizeof(path), "%s/cell_%02d_%02d.png", dir, r, c);
            char letter = read_letter(path, net);
            if (!letter) {
                grid_free(out);
                return -1;
            }
            GRID_AT(out, r, c) = letter;
        }
    }
    return 0;
}

int words_build(const char *dir, int count, const int *lengths,
        const struct Network *net, struct Words *out) {
    *out = (struct Words){0, NULL};
    if (!net || count < 0) {
        return -1;
    }
    if (count == 0) {
        return 0;
    }
    out->list = calloc(count, sizeof(char *));
    if (!out->list) {
        return -1;
    }
    /* count grows word by word so words_free only frees what exists */
    char path[512];
    for (int w = 0; w < count; w++) {
        char *word = malloc(lengths[w] + 1);
        if (!word) {
            words_free(out);
            return -1;
        }
        out->list[w] = word;
        out->count++;
        for (int l = 0; l < lengths[w]; l++) {
            snprintf(path, sizeof(path), "%s/word_%02d_letter_%02d.png", dir,
                    w, l);
            word[l] = read_letter(path, net);
            if (!word[l]) {
                words_free(out);
                return -1;
            }
        }
        word[lengths[w]] = '\0';
    }
    return 0;
}

void grid_free(struct Grid *g) {
    free(g->cells);
    *g = (struct Grid){0, 0, NULL};
}

void words_free(struct Words *w) {
    for (size_t i = 0; i < w->count; i++) {
        free(w->list[i]);
    }
    free(w->list);
    *w = (struct Words){0, NULL};
}
