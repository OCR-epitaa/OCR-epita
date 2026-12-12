#ifndef WORDLIST_SPLIT_H
#define WORDLIST_SPLIT_H

#include "grid_split.h"

struct WordList {
    struct GridBox box;
    int word_count;
    int *letter_counts;
};

/*
 * Locates the word list outside the grid in a binary image.
 * Returns 0 on success, -1 on failure.
 */
int wordlist_locate(const struct Image *img,
        const struct GridBox *grid, struct GridBox *box);

/*
 * Extracts and saves each letter as a LETTER_SIZE square PNG.
 * The input image must already be deskewed and binarized.
 * Words are ordered from top to bottom, letters from left to right.
 * Returns 0 on success, -1 on failure.
 */
int wordlist_split(const struct Image *img,
        const struct GridBox *grid, const char *out_dir,
        struct WordList *result);

/* Releases the dynamically allocated result data. */
void wordlist_free(struct WordList *result);

#endif