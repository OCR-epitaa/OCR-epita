/* test program: ./recognize weights cells_dir rows cols
   reads cells_dir/cell_RR_CC.png (written by grid_split) and prints the
   recognized grid */

#include "../include/network.h"

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "usage: %s weights cells_dir rows cols\n", argv[0]);
        return 1;
    }
    struct Network *net = network_load(argv[1]);
    if (!net) {
        fprintf(stderr, "cannot load %s\n", argv[1]);
        return 1;
    }
    int rows = atoi(argv[3]);
    int cols = atoi(argv[4]);
    char path[512];
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            snprintf(path, sizeof(path), "%s/cell_%02d_%02d.png", argv[2], r,
                    c);
            struct Image *img = image_load(path);
            if (!img) {
                fprintf(stderr, "cannot load %s\n", path);
                network_free(net);
                return 1;
            }
            putchar(network_predict(net, img, NULL));
            image_free(img);
        }
        putchar('\n');
    }
    network_free(net);
    return 0;
}
