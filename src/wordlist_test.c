#include "../include/wordlist_split.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s image out_dir\n", argv[0]);
        return 1;
    }

    struct Image *img = image_load(argv[1]);

    if (!img)
        return 1;

    struct Image *bin = image_binarize(img,
            automatic_threshold_calculator(img));

    image_free(img);

    if (!bin)
        return 1;

    struct GridBox grid;

    if (grid_locate(bin, &grid) != 0) {
        image_free(bin);
        return 1;
    }

    struct WordList result;

    int ret = wordlist_split(bin, &grid, argv[2], &result);

    if (ret == 0) {
        printf("Word list at (%d,%d), size %dx%d\n",
                result.box.x, result.box.y,
                result.box.w, result.box.h);

        printf("%d words found\n", result.word_count);

        for (int i = 0; i < result.word_count; i++) {
            printf("Word %d: %d letters\n",
                    i, result.letter_counts[i]);
        }

        wordlist_free(&result);
    }

    image_free(bin);

    return ret == 0 ? 0 : 1;
}