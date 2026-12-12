#ifndef NETWORK_H
#define NETWORK_H

#include "Image_processing.h"

/* letter images are NET_SIDE x NET_SIDE (same as LETTER_SIZE in grid_split) */
#define NET_SIDE 28
#define NET_INPUT (NET_SIDE * NET_SIDE)
#define NET_HIDDEN 128
#define NET_OUTPUT 26 /* one output per letter, 'A' to 'Z' */

/* one hidden layer: sigmoid on the hidden layer, softmax on the output */
struct Network {
    double w1[NET_HIDDEN][NET_INPUT];
    double b1[NET_HIDDEN];
    double w2[NET_OUTPUT][NET_HIDDEN];
    double b2[NET_OUTPUT];
};

/* Allocates a network with random weights (call srand once before). */
struct Network *network_create(void);
void network_free(struct Network *net);

/* Saves / loads the weights. Return 0 on success, -1 on error
   (network_load returns NULL on error). */
int network_save(const struct Network *net, const char *path);
struct Network *network_load(const char *path);

/* Turns a letter image (any size, dark letter on a light background) into
   NET_INPUT values between 0 (background) and 1 (ink). */
void network_input_from_image(const struct Image *img, double *input);

/* Returns the letter ('A'..'Z') with the highest probability for img, or
   '?' if the arguments are invalid. If confidence is not NULL, it receives
   the probability of that letter (between 0 and 1). */
char network_predict(const struct Network *net, const struct Image *img,
        double *confidence);

/* One step of gradient descent on one sample. input has NET_INPUT values,
   label is 0..25. Returns the cross-entropy loss before the update. */
double network_train_sample(struct Network *net, const double *input,
        int label, double lr);

/* Index (0..25) of the most probable letter for an input vector. */
int network_classify(const struct Network *net, const double *input);

#endif /* NETWORK_H */
