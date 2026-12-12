#include "../include/puzzle.h"

#include <ctype.h>

/* loads path and returns the letter, returns 0 if the file cannot be loaded */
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

/* one letter per cell, read in the order rows then columns */
/* REBUILDS THE ENTIRE GRID in struct grid *out */
int grid_build(const char *dir, int rows, int cols,
        const struct Network *net, struct Grid *out) {
    *out = (struct Grid){0, 0, NULL};
    if (!net || rows <= 0 || cols <= 0) {
        return -1;
    }
    /* one char per cell, no '\0': the grid is not a string */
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

/* one string per word, each allocated at its exact length */
/* REBUILDS THE ENTIRE word in struct Words *out */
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

/* tries every cell as a start, in the 8 directions */
/* ITS THE FUNCTION THAT FINDS THE WORD IN THE GRID */
int grid_find(const struct Grid *g, const char *word, struct Match *m) {
    /* direction d moves by (DX[d], DY[d]): right, left, down, up, then
       the 4 diagonals */
    static const int DX[8] = {1, -1, 0, 0, 1, -1, 1, -1};
    static const int DY[8] = {0, 0, 1, -1, 1, -1, -1, 1};
    int len = (int)strlen(word);
    *m = (struct Match){0, 0, 0, 0, 0};
    if (len == 0) {
        return 0;
    }
    for (int y = 0; y < g->rows; y++) {
        for (int x = 0; x < g->cols; x++) {
            for (int d = 0; d < 8; d++) {
                int ex = x + DX[d] * (len - 1);
                int ey = y + DY[d] * (len - 1);
                /* the last letter would be outside: skip this direction */
                if (ex < 0 || ex >= g->cols || ey < 0 || ey >= g->rows) {
                    continue;
                }
                /* an unreadable letter ('?') never matches */
                int k = 0;
                while (k < len && word[k] != '?' && GRID_AT(g, y + DY[d] * k,
                            x + DX[d] * k) == toupper((unsigned char)word[k])) {
                    k++;
                }
                if (k == len) {
                    *m = (struct Match){1, x, y, ex, ey};
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* frees and empties: a second call does nothing */
void grid_free(struct Grid *g) {
    free(g->cells);
    *g = (struct Grid){0, 0, NULL};
}

/* frees each word, then the array that holds them */
void words_free(struct Words *w) {
    for (size_t i = 0; i < w->count; i++) {
        free(w->list[i]);
    }
    free(w->list);
    *w = (struct Words){0, NULL};
}
