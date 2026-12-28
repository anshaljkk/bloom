CC      = gcc
CFLAGS  = -O2 -std=c99 -Wall -Wextra -Wno-unused-parameter
LDFLAGS = -mwindows -lgdi32 -luser32 -lwinmm -lm
SRCS    = src/main.c src/math3d.c src/renderer.c src/flowers.c src/garden.c
TARGET  = bloom.exe

all: $(TARGET)

$(TARGET): $(SRCS) src/bouquet.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

clean:
	rm -f $(TARGET)
