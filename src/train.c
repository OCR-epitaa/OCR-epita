/* training program: ./train dataset_dir weights_file [epochs] [lr]
   dataset_dir holds one folder per letter (A..Z) with 00001.png, 00002.png...
   Each png is a letter image, dark on light, like the ones from grid_split. */

#include "../include/network.h"

#define MAX_SAMPLES 200000
#define VALID_EVERY 10 /* one sample out of 10 is kept to measure accuracy */

static unsigned char *inputs;
static unsigned char *labels;
static int nb_samples;

/* loads every dataset_dir/L/NNNNN.png, returns the number of samples */
static int load_dataset(const char *dir) {
    char path[512];
    inputs = malloc((size_t)MAX_SAMPLES * NET_INPUT);
    labels = malloc(MAX_SAMPLES);
    if (!inputs || !labels) {
        return -1;
    }
    nb_samples = 0;
    for (int k = 0; k < NET_OUTPUT; k++) {
        for (int n = 1; nb_samples < MAX_SAMPLES; n++) {
            snprintf(path, sizeof(path), "%s/%c/%05d.png", dir, 'A' + k, n);
            struct Image *img = image_load(path);
            if (!img) {
                break;
            }
            double x[NET_INPUT];
            network_input_from_image(img, x);
            for (int i = 0; i < NET_INPUT; i++) {
                inputs[(size_t)nb_samples * NET_INPUT + i] =
                    (unsigned char)(x[i] * 255.0 + 0.5);
            }
            labels[nb_samples++] = (unsigned char)k;
            image_free(img);
        }
    }
    return nb_samples;
}

static void get_input(int s, double *x) {
    for (int i = 0; i < NET_INPUT; i++) {
        x[i] = inputs[(size_t)s * NET_INPUT + i] / 255.0;
    }
}

/* fraction of the samples (s % VALID_EVERY == valid) the network gets right */
static double accuracy(const struct Network *net, int valid) {
    int good = 0;
    int total = 0;
    double x[NET_INPUT];
    for (int s = 0; s < nb_samples; s++) {
        if ((s % VALID_EVERY == 0) != valid) {
            continue;
        }
        get_input(s, x);
        good += network_classify(net, x) == labels[s];
        total++;
    }
    return total ? (double)good / total : 0.0;
}

int main(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        fprintf(stderr, "usage: %s dataset_dir weights [epochs] [lr]\n",
                argv[0]);
        return 1;
    }
    int epochs = argc > 3 ? atoi(argv[3]) : 30;
    double lr = argc > 4 ? atof(argv[4]) : 0.05;
    srand(42);
    if (load_dataset(argv[1]) <= 0) {
        fprintf(stderr, "no image found in %s\n", argv[1]);
        return 1;
    }
    printf("%d samples\n", nb_samples);
    struct Network *net = network_create();
    int *order = malloc(nb_samples * sizeof(int));
    if (!net || !order) {
        return 1;
    }
    int nb_train = 0;
    for (int s = 0; s < nb_samples; s++) {
        if (s % VALID_EVERY != 0) {
            order[nb_train++] = s;
        }
    }
    double x[NET_INPUT];
    for (int epoch = 1; epoch <= epochs; epoch++) {
        /* shuffle the training samples (Fisher-Yates) */
        for (int i = nb_train - 1; i > 0; i--) {
            int j = rand() % (i + 1);
            int tmp = order[i];
            order[i] = order[j];
            order[j] = tmp;
        }
        double loss = 0.0;
        for (int i = 0; i < nb_train; i++) {
            get_input(order[i], x);
            loss += network_train_sample(net, x, labels[order[i]], lr);
        }
        printf("epoch %d, loss %.4f, train %.2f%%, validation %.2f%%\n",
                epoch, loss / nb_train, 100 * accuracy(net, 0),
                100 * accuracy(net, 1));
        fflush(stdout);
    }
    int ret = network_save(net, argv[2]);
    if (ret != 0) {
        fprintf(stderr, "cannot save %s\n", argv[2]);
    }
    network_free(net);
    free(order);
    free(inputs);
    free(labels);
    return ret == 0 ? 0 : 1;
}
