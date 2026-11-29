/* test program: ./splitter image.png out_dir */

#include "../include/grid_split.h"

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s image out_dir\n", argv[0]);
        return 1;
    }
    struct Image *img = image_load(argv[1]);
    if (!img) {
        fprintf(stderr, "cannot load %s\n", argv[1]);
        return 1;
    }
    int rows = 0;
    int cols = 0;
    int ret = grid_split(img, argv[2], &rows, &cols);
    if (ret == 0) {
        printf("%d rows, %d columns\n", rows, cols);
    }
    image_free(img);
    return ret == 0 ? 0 : 1;
}
