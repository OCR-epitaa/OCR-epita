/* solver: ./solver grid_file word
   grid_file holds one line of uppercase letters per row of the grid.
   Prints (x0,y0)(x1,y1), the column and row of the first and last letter
   of word, or "Not found". */

#include <ctype.h>

#include "../include/puzzle.h"

/* reads the whole file into a '\0'-terminated string, NULL on error */
static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t size = 0;
    size_t cap = 1024;
    char *text = malloc(cap);
    int c;
    while (text && (c = fgetc(f)) != EOF) {
        if (size + 1 >= cap) {
            cap *= 2;
            char *bigger = realloc(text, cap);
            if (!bigger) {
                free(text);
                text = NULL;
                break;
            }
            text = bigger;
        }
        text[size++] = (char)c;
    }
    fclose(f);
    if (text) {
        text[size] = '\0';
    }
    return text;
}

/* fills g from the text of the file: every non-empty line is a row, all
   rows must have the same length. Returns 0 on success, -1 otherwise. */
static int parse_grid(char *text, struct Grid *g) {
    *g = (struct Grid){0, 0, NULL};
    size_t len = strlen(text);
    g->cells = malloc(len + 1);
    if (!g->cells) {
        return -1;
    }
    char *line = strtok(text, "\r\n");
    while (line) {
        int n = (int)strlen(line);
        /* trailing spaces are ignored */
        while (n > 0 && isspace((unsigned char)line[n - 1])) {
            n--;
        }
        if (n > 0) {
            if (g->rows > 0 && n != g->cols) {
                grid_free(g);
                return -1;
            }
            g->cols = n;
            for (int i = 0; i < n; i++) {
                g->cells[g->rows * n + i] =
                    (char)toupper((unsigned char)line[i]);
            }
            g->rows++;
        }
        line = strtok(NULL, "\r\n");
    }
    if (g->rows == 0) {
        grid_free(g);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s grid_file word\n", argv[0]);
        return 1;
    }
    char *text = read_file(argv[1]);
    if (!text) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    struct Grid grid;
    int ok = parse_grid(text, &grid) == 0;
    free(text);
    if (!ok) {
        fprintf(stderr, "%s is not a valid grid\n", argv[1]);
        return 1;
    }
    struct Match m;
    if (grid_find(&grid, argv[2], &m)) {
        printf("(%d,%d)(%d,%d)\n", m.x0, m.y0, m.x1, m.y1);
    } else {
        printf("Not found\n");
    }
    grid_free(&grid);
    return 0;
}
