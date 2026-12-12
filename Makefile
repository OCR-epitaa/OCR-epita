CC = gcc
CPPFLAGS = -Iinclude $(shell sdl2-config --cflags)
CFLAGS = -Wall -Wextra -Wvla -Werror -std=c99 -pedantic
LDLIBS = $(shell sdl2-config --libs) -lSDL2_image -lm

# GTK 3, only for the interface. -isystem instead of -I: warnings
# coming from the GTK headers themselves are not reported (-Werror).
GTK_CFLAGS = $(patsubst -I%,-isystem %,$(shell pkg-config --cflags gtk+-3.0))
GTK_LIBS = $(shell pkg-config --libs gtk+-3.0)

# ---- sources of each program ---------------------------------------------

SPLITTER_SRCS = src/splitter.c src/grid_split.c src/Image_processing.c

WORDLIST_SRCS = src/wordlist_test.c src/wordlist_split.c src/grid_split.c \
                src/Image_processing.c

GUI_SRCS = src/main.c src/gui.c src/pipeline.c src/puzzle.c src/network.c \
           src/grid_split.c src/wordlist_split.c src/Image_processing.c

# puzzle.c (grid_find) needs network.c, which needs Image_processing.c
SOLVER_SRCS = src/solver.c src/puzzle.c src/network.c src/Image_processing.c

NN_SRCS = src/network.c src/Image_processing.c
TRAIN_SRCS = src/train.c $(NN_SRCS)
RECOGNIZE_SRCS = src/recognize.c $(NN_SRCS)

# ---- programs --------------------------------------------------------------

PROGRAMS = ocr solver splitter wordlist_test train recognize

# first rule = what plain "make" builds
all: ocr solver

ocr: $(GUI_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(GTK_LIBS) $(LDLIBS)

# only gui.c includes GTK
src/gui.o: CPPFLAGS += $(GTK_CFLAGS)

solver: $(SOLVER_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

splitter: $(SPLITTER_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

wordlist_test: $(WORDLIST_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

train: $(TRAIN_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

recognize: $(RECOGNIZE_SRCS:.c=.o)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# short names
gui: ocr
grid: splitter
wordlist: wordlist_test
network: train recognize

# ---- cleaning --------------------------------------------------------------

# every source of every program, each listed once
ALL_SRCS = $(sort $(GUI_SRCS) $(SOLVER_SRCS) $(SPLITTER_SRCS) $(WORDLIST_SRCS) \
           $(TRAIN_SRCS) $(RECOGNIZE_SRCS))
OBJS = $(ALL_SRCS:.c=.o)

# editing any header rebuilds every .o (simpler than tracking which file
# includes which header)
$(OBJS): $(wildcard include/*.h)

clean:
	$(RM) $(PROGRAMS) $(OBJS)
	$(RM) -r out

.PHONY: all gui grid wordlist network clean
