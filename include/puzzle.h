#ifndef PUZZLE_H
#define PUZZLE_H

#include <stddef.h>
#include "Image_processing.h"
#include "network.h"

/* The letters of the grid, row-major: cell (r, c) is cells[r * cols + c]. */
struct Grid {
    int rows;
    int cols;
    char *cells;
};

/* The words to find, each one '\0'-terminated. */
struct Words {
    size_t count;
    char **list;
};

#define GRID_AT(g, r, c) ((g)->cells[(r) * (g)->cols + (c)])

/* Reads dir/cell_RR_CC.png (written by grid_split) and recognizes each cell
   with net. A letter the network cannot read becomes '?'.
   Returns 0 on success, -1 on error (out is then left empty). */
int grid_build(const char *dir, int rows, int cols,
        const struct Network *net, struct Grid *out);

/* Reads dir/word_WW_letter_LL.png (written by wordlist_split) and recognizes
   each letter with net. lengths[i] is the number of letters of word i.
   Returns 0 on success, -1 on error (out is then left empty). */
int words_build(const char *dir, int count, const int *lengths,
        const struct Network *net, struct Words *out);

/* Where a word is in the grid: (x0, y0) is its first letter and (x1, y1)
   its last one, x is the column and y the row (the solver's format). */
struct Match {
    int found;
    int x0;
    int y0;
    int x1;
    int y1;
};

/* Looks for word (any case) in the 8 directions. Returns 1 and fills m if
   it is found, 0 otherwise (m->found is then 0). */
int grid_find(const struct Grid *g, const char *word, struct Match *m);

/* Both can be called twice safely. */
void grid_free(struct Grid *g);
void words_free(struct Words *w);

#endif /* PUZZLE_H */
