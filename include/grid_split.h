#ifndef GRID_SPLIT_H
#define GRID_SPLIT_H

#include "Image_processing.h"

#define LETTER_SIZE 28

/* Cuts the grid out of a grayscale image and saves one LETTER_SIZE x
   LETTER_SIZE png per cell as out_dir/cell_RR_CC.png (RR = row, CC = column).
   The cropped grid is saved as out_dir/grid.png. rows and cols may be NULL.
   Returns 0 on success, -1 on error. */
int grid_split(const struct Image *img, const char *out_dir, int *rows,
        int *cols);

#endif /* GRID_SPLIT_H */
