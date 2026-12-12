#ifndef GRID_SPLIT_H
#define GRID_SPLIT_H

#include "Image_processing.h"

#define LETTER_SIZE 28

/* Position of the grid in an image, in pixels: (x, y) is the top-left pixel
   of the grid ((0, 0) is the top-left pixel of the image), w and h are its
   width and height. */
struct GridBox {
    int x;
    int y;
    int w;
    int h;
};

/* Finds the grid in a grayscale image and writes its position in box.
   Returns 0 on success, -1 if there is no grid. */
int grid_locate(const struct Image *img, struct GridBox *box);

/* Cuts the grid out of a grayscale image and saves one LETTER_SIZE x
   LETTER_SIZE png per cell as out_dir/cell_RR_CC.png (RR = row, CC = column).
   The cropped grid is saved as out_dir/grid.png.
   box is the position of the grid in img. It must contain the whole grid with
   its outer border, a little white around it is fine. If box is NULL, the
   grid is located with grid_locate. rows and cols may be NULL.
   Returns 0 on success, -1 on error. */
int grid_split(const struct Image *img, const struct GridBox *box,
        const char *out_dir, int *rows, int *cols);

#endif /* GRID_SPLIT_H */
