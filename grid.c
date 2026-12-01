#include "grid.h"

// Converts a lowercase letter to uppercase, other characters are unchanged
char to_upper (char c) {
  if (c >= 'a' && c <= 'z') {
    return (char)(c - 'a' + 'A');
  }
  return c;
}

struct Grid *initialize_grid (const char *str, int size, int w, int h) {
  // 'w > size / h' is the same as 'size < w * h' without any overflow
  if (!str || w <= 0 || h <= 0 || w > size / h) {
    return NULL;
  }

  struct Grid *grid = malloc(sizeof(struct Grid));
  if (!grid) {
    return NULL;
  }

  grid->height = h;
  grid->width = w;
  grid->table = malloc((size_t)w * (size_t)h);
  if (!(grid->table)) {
    free(grid);
    return NULL;
  }

  for (int i = 0; i < w * h; i++) {
    char c = to_upper(str[i]);
    if (c >= 'A' && c <= 'Z') {
      (grid->table)[i] = c;
    } else {
      // Unknown character (for example a letter the OCR could not read)
      (grid->table)[i] = '?';
    }
  }

  return grid;
}

void free_grid (struct Grid *grid) {
  if (!grid) {
    return;
  }
  free(grid->table);
  free(grid);
}

int find_word (const struct Grid *grid, const char *word,
               struct Match *match) {
  if (!grid || !(grid->table) || !word || !match) {
    return -1;
  }

  size_t len = strlen(word);
  if (len == 0) {
    return -1;
  }

  // The 8 directions: right, left, down, up and the 4 diagonals
  int dir_x[8] = {1, -1, 0, 0, 1, 1, -1, -1};
  int dir_y[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  char first = to_upper(word[0]);

  // Goes through each cell, row by row
  for (int y = 0; y < grid->height; y++) {
    for (int x = 0; x < grid->width; x++) {
      if ((grid->table)[y * grid->width + x] != first) {
        continue;
      }

      // A word of one letter starts and ends on the same cell
      if (len == 1) {
        match->x1 = x;
        match->y1 = y;
        match->x2 = x;
        match->y2 = y;
        return 1;
      }

      // Looks around the first letter, one direction at a time
      for (int d = 0; d < 8; d++) {
        size_t k = 1;
        int cur_x = x + dir_x[d];
        int cur_y = y + dir_y[d];

        // Follows the direction until a letter is wrong, the border of
        // the grid is reached or the end of the word is reached
        while (k < len && cur_x >= 0 && cur_x < grid->width
               && cur_y >= 0 && cur_y < grid->height
               && (grid->table)[cur_y * grid->width + cur_x]
                  == to_upper(word[k])) {
          cur_x += dir_x[d];
          cur_y += dir_y[d];
          k++;
        }

        if (k == len) {
          match->x1 = x;
          match->y1 = y;
          match->x2 = x + dir_x[d] * (int)(len - 1);
          match->y2 = y + dir_y[d] * (int)(len - 1);
          return 1;
        }
      }
    }
  }

  return 0;
}

struct Match *solve_grid (const struct Grid *grid, const char **words) {
  if (!grid || !words) {
    return NULL;
  }

  size_t count = 0;
  while (words[count]) {
    count++;
  }
  if (count == 0) {
    return NULL;
  }

  struct Match *result = malloc(count * sizeof(struct Match));
  if (!result) {
    return NULL;
  }

  for (size_t i = 0; i < count; i++) {
    if (find_word(grid, words[i], &(result[i])) != 1) {
      // Not found or invalid word
      result[i].x1 = -1;
      result[i].y1 = -1;
      result[i].x2 = -1;
      result[i].y2 = -1;
    }
  }

  return result;
}
