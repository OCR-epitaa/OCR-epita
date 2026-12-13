#ifndef PIPELINE_H
#define PIPELINE_H

#include "grid_split.h"
#include "wordlist_split.h"
#include "network.h"
#include "puzzle.h"

/* The steps, in the order they run. No GTK and no SDL window here: the
   interface only calls pipeline_run and shows what it returns. */
enum Step {
    STEP_GRAY,          /* image loaded in shades of gray */
    STEP_CLEANED,       /* noise reduction and contrast */
    STEP_BINARY,        /* black and white */
    STEP_ROTATED,       /* deskewed, black and white */
    STEP_DETECTION,     /* grid_box and list_box found */
    STEP_LETTERS,       /* every letter cut out */
    STEP_RECOGNIZED,    /* grid and words read by the network */
    STEP_SOLVED,        /* matches found */
    STEP_COUNT
};

/* How the STEP_BINARY step turns the gray image into black and white.
   The values are the positions of the choices in the interface. */
enum Binarization {
    BINARIZE_ADAPTIVE,  /* local threshold, each pixel against its
                           neighborhood */
    BINARIZE_OTSU       /* one global threshold for the whole image */
};

struct PipelineOptions {
    const char *path;           /* image to process */
    int denoise;                /* 1: median filter */
    int contrast;               /* 1: contrast stretching */
    int auto_deskew;            /* 1: detect the angle, 0: use angle */
    double angle;               /* degrees, used if auto_deskew is 0 */
    const char *out_dir;        /* where the letter images are written */
    const struct Network *net;  /* NULL: the recognition step fails */
    int binarization;           /* a value of enum Binarization */
};

struct PipelineResult {
    int done;                   /* steps 0 .. done - 1 succeeded */
    char info[STEP_COUNT][96];  /* one line per step, or why it failed */
    /* image of each step that has one (NULL for RECOGNIZED and SOLVED,
       they are drawn from grid, words and matches) */
    struct Image *images[STEP_COUNT];
    double angle;               /* rotation applied, in degrees */
    struct GridBox grid_box;    /* position in the rotated image */
    struct GridBox list_box;
    int rows;                   /* cells of the grid */
    int cols;
    struct WordList list;       /* number of letters of each word */
    struct Grid grid;
    struct Words words;
    struct Match *matches;      /* words.count entries */
};

/* Short English name of a step ("Rotated"...). */
const char *pipeline_step_name(int step);

/* Runs the steps in order until one fails. r is overwritten: free a
   previous result with pipeline_free first. Returns r->done. */
int pipeline_run(const struct PipelineOptions *opt, struct PipelineResult *r);

/* Frees everything in r and leaves it empty. */
void pipeline_free(struct PipelineResult *r);

#endif /* PIPELINE_H */
