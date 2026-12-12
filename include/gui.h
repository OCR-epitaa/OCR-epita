#ifndef GUI_H
#define GUI_H

#include "network.h"

/* Starts GTK. Call it first: it removes the GTK options from argv. */
void gui_init(int *argc, char ***argv);

/* Opens the window and returns when it is closed.
   net is the trained network, or NULL: recognition is then disabled.
   weights is the file net was loaded from, only used in messages. */
void gui_run(const struct Network *net, const char *weights);

#endif /* GUI_H */
