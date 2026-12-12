CC = gcc
CPPFLAGS = $(shell sdl2-config --cflags) $(shell pkg-config --cflags SDL2_ttf)
CFLAGS = -Wall -Wextra -Wvla -Werror -std=c99 -pedantic -Iinclude
LDLIBS = $(shell sdl2-config --libs) -lSDL2_image -lSDL2_ttf -lm

SRCS = src/window.c src/button.c src/main.c src/ui.c src/ui_render.c src/bitmap.c src/Image_processing.c
OBJS = $(SRCS:.c=.o)
TARGET = button

<<<<<<< HEAD
GRID_SRCS = src/splitter.c src/grid_split.c src/Image_processing.c
GRID_OBJS = $(GRID_SRCS:.c=.o)
GRID_TARGET = splitter

NN_COMMON = src/network.c src/Image_processing.c
TRAIN_OBJS = src/train.o $(NN_COMMON:.c=.o)
RECOGNIZE_OBJS = src/recognize.o $(NN_COMMON:.c=.o)
=======
WORDLIST_OBJS = src/wordlist_test.o \
                src/wordlist_split.o \
                src/grid_split.o \
                src/Image_processing.o

wordlist_test: $(WORDLIST_OBJS)
	$(CC) $(LDFLAGS) $(WORDLIST_OBJS) -o $@ $(LDLIBS)
>>>>>>> word/grid_process

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $(TARGET) $(LDLIBS)

grid: $(GRID_TARGET)

$(GRID_TARGET): $(GRID_OBJS)
	$(CC) $(LDFLAGS) $(GRID_OBJS) -o $(GRID_TARGET) $(LDLIBS)

network: train recognize

train: $(TRAIN_OBJS)
	$(CC) $(LDFLAGS) $(TRAIN_OBJS) -o train $(LDLIBS)

recognize: $(RECOGNIZE_OBJS)
	$(CC) $(LDFLAGS) $(RECOGNIZE_OBJS) -o recognize $(LDLIBS)

clean:
<<<<<<< HEAD
	$(RM) $(TARGET) $(OBJS)
	$(RM) $(GRID_TARGET) $(GRID_OBJS)
	$(RM) train recognize $(TRAIN_OBJS) $(RECOGNIZE_OBJS)
	$(RM) -r out
=======
	$(RM) $(TARGET) $(OBJS) wordlist_test $(WORDLIST_OBJS)
>>>>>>> word/grid_process

.PHONY: all grid network clean
