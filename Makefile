CC      ?= gcc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra
LDLIBS  = -lX11 -lm
SRC     = src/main.c src/game.c src/platform_x11.c

raycaster: $(SRC) src/platform.h src/game.h
	$(CC) $(CFLAGS) $(SRC) -o $@ $(LDLIBS)

run: raycaster
	./raycaster

clean:
	rm -f raycaster

.PHONY: run clean
