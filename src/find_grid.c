#include "../include/Image_processing.h"

/* proj[i] = ink pixels in column (or row) i. Returns number of lines. */
int find_lines(const int *proj, int n, int thresh, int *pos)
{
    int count = 0, i = 0;
    while (i < n)
    {
        if (proj[i] < thresh)
        {
            i++;
            continue;
        }
        int start = i;
        while (i < n && proj[i] >= thresh)
            i++;
        pos[count++] = (start + i - 1) / 2;   /* centre of the line */
    }
    return count; /*returns the number of lines*/
}

struct Image *grid_finder(struct *Image img){

    int width = img->width;
    int height = img->height;

    int proj_col[height];
    for (int col = 0; col < height; col++){
        proj_col[col] = 0;
        for (int row = 0; row < width; row++){
            proj[col] += img->pixels[row * width + col];
        }
     }
     int proj_row[width];
     for (int row = 0; row < width)
    
}


