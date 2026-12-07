# Makefile - conciliar (C11 + SQLite amalgamation)
# Las recetas empiezan con '>' en vez de TAB (más fácil de copiar y pegar).
.RECIPEPREFIX = >

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -Ilib/sqlite
LDLIBS  = -lpthread -ldl -lm

SRC     = $(wildcard src/*.c)
OBJ     = $(patsubst src/%.c,build/%.o,$(SRC))
SQLITE  = build/sqlite3.o

all: conciliar

conciliar: $(OBJ) $(SQLITE)
> $(CC) -o $@ $^ $(LDLIBS)

build/%.o: src/%.c $(wildcard src/*.h) | build
> $(CC) $(CFLAGS) -c $< -o $@

$(SQLITE): lib/sqlite/sqlite3.c | build
> $(CC) -O2 -c $< -o $@

build:
> mkdir -p build

clean:
> rm -rf build conciliar

.PHONY: all clean
