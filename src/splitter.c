/* test program: ./splitter image.png out_dir [x y w h]
   without x y w h the grid is located automatically */

#include "../include/grid_split.h"

int main(int argc, char **argv) {
    if (argc != 3 && argc != 7) {
        fprintf(stderr, "usage: %s image out_dir [x y w h]\n", argv[0]);
        return 1;
    }
    struct Image *img = image_load(argv[1]);
    if (!img) {
        fprintf(stderr, "cannot load %s\n", argv[1]);
        return 1;
    }
    struct GridBox box;
    if (argc == 7) {
        box.x = atoi(argv[3]);
        box.y = atoi(argv[4]);
        box.w = atoi(argv[5]);
        box.h = atoi(argv[6]);
    } else if (grid_locate(img, &box) != 0) {
        image_free(img);
        return 1;
    }
    printf("grid at (%d,%d) size %dx%d\n", box.x, box.y, box.w, box.h);
    int rows = 0;
    int cols = 0;
    int ret = grid_split(img, &box, argv[2], &rows, &cols);
    if (ret == 0) {
        printf("%d rows, %d columns\n", rows, cols);
    }
    image_free(img);
    return ret == 0 ? 0 : 1;
}
