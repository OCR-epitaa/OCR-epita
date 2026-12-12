/* OCR Word Search Solver: ./ocr [weights]
   weights is the trained network, weights.bin by default. Run it from the
   root of the project: the letter images are written to out/. */

#include "../include/gui.h"

#define DEFAULT_WEIGHTS "weights.bin"

int main(int argc, char **argv) {
    gui_init(&argc, &argv);
    const char *weights = argc > 1 ? argv[1] : DEFAULT_WEIGHTS;
    struct Network *net = network_load(weights);
    if (!net) {
        fprintf(stderr, "cannot load %s: recognition is disabled\n",
                weights);
    }
    gui_run(net, weights);
    network_free(net);
    return 0;
}
