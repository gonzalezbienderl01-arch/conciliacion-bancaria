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

# Corre todo con los datos de ejemplo (para la presentación)
demo: conciliar
> rm -f conciliacion.db conciliacion.db-*
> ./conciliar importar datos/banco_noviembre.csv datos/contabilidad_noviembre.csv
> @echo
> ./conciliar cuadrar
> @echo
> ./conciliar reporte

# Pruebas: las del lector CSV y las del programa completo
build/test_csv: pruebas/test_csv.c src/csv.c src/csv.h | build
> $(CC) $(CFLAGS) -Isrc pruebas/test_csv.c src/csv.c -o $@

test: conciliar build/test_csv
> ./build/test_csv
> sh pruebas/pruebas.sh

clean:
> rm -rf build conciliar

.PHONY: all demo test clean
