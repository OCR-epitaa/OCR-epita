#include "../include/network.h"

static double sigmoid(double x) {
    if (x >= 0.0) {
        return 1.0 / (1.0 + exp(-x));
    }
    double e = exp(x);
    return e / (1.0 + e);
}

/* uniform in [0, 1) */
static double rand_uniform(void) {
    return (double)rand() / ((double)RAND_MAX + 1.0);
}

/* gaussian with mean 0 and standard deviation 1 (Box-Muller) */
static double rand_gauss(void) {
    double u1 = rand_uniform() + 1e-12;
    double u2 = rand_uniform();
    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
}

struct Network *network_create(void) {
    struct Network *net = malloc(sizeof(struct Network));
    if (!net) {
        return NULL;
    }
    /* dividing by sqrt(number of inputs) keeps the sums small at the start,
       so the sigmoids are not saturated */
    for (int j = 0; j < NET_HIDDEN; j++) {
        net->b1[j] = 0.0;
        for (int i = 0; i < NET_INPUT; i++) {
            net->w1[j][i] = rand_gauss() / sqrt((double)NET_INPUT);
        }
    }
    for (int k = 0; k < NET_OUTPUT; k++) {
        net->b2[k] = 0.0;
        for (int j = 0; j < NET_HIDDEN; j++) {
            net->w2[k][j] = rand_gauss() / sqrt((double)NET_HIDDEN);
        }
    }
    return net;
}

void network_free(struct Network *net) {
    free(net);
}

int network_save(const struct Network *net, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        return -1;
    }
    size_t n = fwrite(net, sizeof(struct Network), 1, f);
    int closed = fclose(f);
    return (n == 1 && closed == 0) ? 0 : -1;
}

struct Network *network_load(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    struct Network *net = malloc(sizeof(struct Network));
    if (!net) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(net, sizeof(struct Network), 1, f);
    /* the file must hold exactly one network */
    int extra = fgetc(f);
    fclose(f);
    if (n != 1 || extra != EOF) {
        free(net);
        return NULL;
    }
    return net;
}

void network_input_from_image(const struct Image *img, double *input) {
    /* each of the NET_SIDE x NET_SIDE inputs is the mean ink of the block of
       pixels it covers (the identity if the image is already 28 x 28) */
    for (int i = 0; i < NET_SIDE; i++) {
        int r0 = i * img->height / NET_SIDE;
        int r1 = (i + 1) * img->height / NET_SIDE;
        if (r1 <= r0) r1 = r0 + 1;
        for (int j = 0; j < NET_SIDE; j++) {
            int c0 = j * img->width / NET_SIDE;
            int c1 = (j + 1) * img->width / NET_SIDE;
            if (c1 <= c0) c1 = c0 + 1;
            long sum = 0;
            int total = 0;
            for (int r = r0; r < r1 && r < img->height; r++) {
                for (int c = c0; c < c1 && c < img->width; c++) {
                    sum += 255 - img->pixels[r * img->width + c];
                    total++;
                }
            }
            input[i * NET_SIDE + j] = total ? sum / (255.0 * total) : 0.0;
        }
    }
}

/* forward pass: fills h (hidden activations) and o (probabilities) */
static void forward(const struct Network *net, const double *x, double *h,
        double *o) {
    for (int j = 0; j < NET_HIDDEN; j++) {
        double z = net->b1[j];
        for (int i = 0; i < NET_INPUT; i++) {
            z += net->w1[j][i] * x[i];
        }
        h[j] = sigmoid(z);
    }
    double z[NET_OUTPUT];
    double max = -1e300;
    for (int k = 0; k < NET_OUTPUT; k++) {
        z[k] = net->b2[k];
        for (int j = 0; j < NET_HIDDEN; j++) {
            z[k] += net->w2[k][j] * h[j];
        }
        if (z[k] > max) max = z[k];
    }
    /* softmax, the max is subtracted so exp never overflows */
    double sum = 0.0;
    for (int k = 0; k < NET_OUTPUT; k++) {
        o[k] = exp(z[k] - max);
        sum += o[k];
    }
    for (int k = 0; k < NET_OUTPUT; k++) {
        o[k] /= sum;
    }
}

int network_classify(const struct Network *net, const double *input) {
    double h[NET_HIDDEN];
    double o[NET_OUTPUT];
    forward(net, input, h, o);
    int best = 0;
    for (int k = 1; k < NET_OUTPUT; k++) {
        if (o[k] > o[best]) best = k;
    }
    return best;
}

char network_predict(const struct Network *net, const struct Image *img,
        double *confidence) {
    if (!net || !img || !img->pixels || img->width <= 0 || img->height <= 0) {
        return '?';
    }
    double x[NET_INPUT];
    double h[NET_HIDDEN];
    double o[NET_OUTPUT];
    network_input_from_image(img, x);
    forward(net, x, h, o);
    int best = 0;
    for (int k = 1; k < NET_OUTPUT; k++) {
        if (o[k] > o[best]) best = k;
    }
    if (confidence) {
        *confidence = o[best];
    }
    return (char)('A' + best);
}

double network_train_sample(struct Network *net, const double *input,
        int label, double lr) {
    double h[NET_HIDDEN];
    double o[NET_OUTPUT];
    forward(net, input, h, o);
    double loss = -log(o[label] + 1e-12);

    /* softmax + cross-entropy: the error of output k is o[k] - target[k] */
    double d2[NET_OUTPUT];
    for (int k = 0; k < NET_OUTPUT; k++) {
        d2[k] = o[k] - (k == label ? 1.0 : 0.0);
    }
    /* hidden errors, computed before w2 changes */
    double d1[NET_HIDDEN];
    for (int j = 0; j < NET_HIDDEN; j++) {
        double sum = 0.0;
        for (int k = 0; k < NET_OUTPUT; k++) {
            sum += net->w2[k][j] * d2[k];
        }
        d1[j] = sum * h[j] * (1.0 - h[j]);
    }
    for (int k = 0; k < NET_OUTPUT; k++) {
        for (int j = 0; j < NET_HIDDEN; j++) {
            net->w2[k][j] -= lr * d2[k] * h[j];
        }
        net->b2[k] -= lr * d2[k];
    }
    for (int j = 0; j < NET_HIDDEN; j++) {
        for (int i = 0; i < NET_INPUT; i++) {
            net->w1[j][i] -= lr * d1[j] * input[i];
        }
        net->b1[j] -= lr * d1[j];
    }
    return loss;
}
