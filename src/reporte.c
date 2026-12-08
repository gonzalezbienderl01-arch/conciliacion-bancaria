/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* reporte.c - etapa 3: explicar cada diferencia y dar la alarma
 *
 * Toma los movimientos que `cuadrar` dejó sin pareja y les pone un tipo:
 *
 *   MONTO DISTINTO   misma referencia en los dos lados, pero otro monto
 *                    (casi siempre un error al digitar)
 *   DUPLICADO        igual a otro movimiento que ya cuadró (registrado dos veces)
 *   SOLO EN BANCO    el banco lo tiene y contabilidad no (comisiones, impuestos,
 *                    depósitos que nadie registró)
 *   SOLO EN CONTAB.  contabilidad lo tiene y el banco no (cheques sin cobrar,
 *                    pagos que no salieron)
 *
 * Cada alarma guarda su "efecto": cuánto aporta a la diferencia
 * banco - contabilidad. La suma de todos los efectos tiene que dar la
 * diferencia de saldos; si no, algo quedó sin explicar.
 */
#define _POSIX_C_SOURCE 200809L
#include "reporte.h"
#include "csv.h"
#include "datos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define RUTA_ALARMAS "alarmas.txt"
#define MAX_MOV      4096

typedef struct {
    long long id;
    char      fecha[11];
    char      ref[40];      /* "" si no tiene referencia */
    char      desc[96];
    long long monto;        /* centavos */
    int       usado;        /* ya se le asignó una alarma */
} Mov;

typedef struct {
    const char *tipo;       /* texto corto que se guarda en la tabla */
    const char *origen;     /* "banco" o "contabilidad" */
    long long   mov_id;
    char        fecha[11];
    char        ref[40];
    long long   efecto;     /* aporte a la diferencia banco - contabilidad */
    char        detalle[256];
    const char *accion;     /* qué hacer para corregirlo */
} Alarma;

/* Colores solo si la salida es la terminal (no en un archivo) */
static int con_color;
#define ROJO     (con_color ? "\033[1;31m" : "")
#define VERDE    (con_color ? "\033[1;32m" : "")
#define AMARILLO (con_color ? "\033[33m" : "")
#define NORMAL   (con_color ? "\033[0m" : "")

/* Copia texto de una columna (NULL se vuelve "") */
static void copiar_col(sqlite3_stmt *st, int col, char *dst, size_t n)
{
    const unsigned char *t = sqlite3_column_text(st, col);
    snprintf(dst, n, "%s", t ? (const char *)t : "");
}

/* Lee los movimientos sin pareja de una tabla. Devuelve cuántos o -1. */
static int leer_sin_pareja(sqlite3 *db, Origen origen, Mov *v, int max)
{
    const char *sql = (origen == ORIGEN_BANCO)
        ? "SELECT id, fecha, referencia, descripcion, monto FROM banco "
          "WHERE conciliado = 0 ORDER BY fecha, id;"
        : "SELECT id, fecha, referencia, descripcion, monto FROM contabilidad "
          "WHERE conciliado = 0 ORDER BY fecha, id;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    int n = 0, rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW && n < max) {
        Mov *m = &v[n++];
        m->id = sqlite3_column_int64(st, 0);
        copiar_col(st, 1, m->fecha, sizeof m->fecha);
        copiar_col(st, 2, m->ref, sizeof m->ref);
        copiar_col(st, 3, m->desc, sizeof m->desc);
        m->monto = sqlite3_column_int64(st, 4);
        m->usado = 0;
    }
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
        fprintf(stderr, "Error al leer: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    if (rc == SQLITE_ROW) {
        fprintf(stderr, "Error: demasiados movimientos sin pareja (máximo %d)\n", max);
        return -1;
    }
    return n;
}

/* ¿Hay otro movimiento ya cuadrado igual a este? (mismo monto y misma
   referencia; sin referencia: mismo monto, descripción y ±3 días).
   Devuelve 1 si sí, 0 si no, -1 si hay error. */
static int es_duplicado(sqlite3 *db, Origen origen, const Mov *m)
{
    const char *sql = (origen == ORIGEN_BANCO)
        ? "SELECT COUNT(*) FROM banco WHERE conciliado = 1 AND monto = ?1 AND "
          "((?2 <> '' AND referencia = ?2) OR (?2 = '' AND referencia IS NULL AND "
          "descripcion = ?3 AND abs(julianday(fecha) - julianday(?4)) <= 3));"
        : "SELECT COUNT(*) FROM contabilidad WHERE conciliado = 1 AND monto = ?1 AND "
          "((?2 <> '' AND referencia = ?2) OR (?2 = '' AND referencia IS NULL AND "
          "descripcion = ?3 AND abs(julianday(fecha) - julianday(?4)) <= 3));";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_int64(st, 1, m->monto);
    sqlite3_bind_text(st, 2, m->ref, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 3, m->desc, -1, SQLITE_STATIC);
    sqlite3_bind_text(st, 4, m->fecha, -1, SQLITE_STATIC);
    int res = -1;
    if (sqlite3_step(st) == SQLITE_ROW)
        res = sqlite3_column_int(st, 0) > 0;
    sqlite3_finalize(st);
    return res;
}

static void nueva_alarma(Alarma *a, const char *tipo, const char *origen,
                         const Mov *m, long long efecto, const char *accion)
{
    a->tipo = tipo;
    a->origen = origen;
    a->mov_id = m->id;
    snprintf(a->fecha, sizeof a->fecha, "%s", m->fecha);
    snprintf(a->ref, sizeof a->ref, "%s", m->ref[0] ? m->ref : "(sin ref.)");
    a->efecto = efecto;
    a->accion = accion;
}

/* Arma la lista de alarmas. Devuelve cuántas o -1. */
static int clasificar(sqlite3 *db, Mov *b, int nb, Mov *c, int nc, Alarma *al, int max)
{
    int n = 0;
    char m1[32], m2[32];

    /* 1. MONTO DISTINTO: misma referencia en los dos lados */
    for (int i = 0; i < nb; i++) {
        if (b[i].ref[0] == '\0')
            continue;
        for (int j = 0; j < nc; j++) {
            if (c[j].usado || strcmp(b[i].ref, c[j].ref) != 0)
                continue;
            if (n == max)
                return -1;
            Alarma *a = &al[n++];
            nueva_alarma(a, "monto_distinto", "banco", &b[i], b[i].monto - c[j].monto,
                         "Revisar el comprobante y corregir el monto donde esté mal.");
            pesos_a_texto(b[i].monto, m1, sizeof m1);
            pesos_a_texto(c[j].monto, m2, sizeof m2);
            snprintf(a->detalle, sizeof a->detalle,
                     "Banco: %s, contabilidad: %s (%s)", m1, m2, b[i].desc);
            b[i].usado = c[j].usado = 1;
            break;
        }
    }

    /* 2. DUPLICADOS y 3. SOLO EN UN LADO */
    for (int lado = 0; lado < 2; lado++) {
        Origen origen = lado == 0 ? ORIGEN_BANCO : ORIGEN_CONTABILIDAD;
        Mov *v = lado == 0 ? b : c;
        int nv = lado == 0 ? nb : nc;
        for (int i = 0; i < nv; i++) {
            if (v[i].usado)
                continue;
            int dup = es_duplicado(db, origen, &v[i]);
            if (dup < 0 || n == max)
                return -1;
            Alarma *a = &al[n++];
            long long efecto = lado == 0 ? v[i].monto : -v[i].monto;
            pesos_a_texto(v[i].monto, m1, sizeof m1);

            if (dup) {
                nueva_alarma(a, "duplicado", lado == 0 ? "banco" : "contabilidad", &v[i], efecto,
                             lado == 0 ? "Reclamar al banco el cargo repetido."
                                       : "Anular el registro repetido en contabilidad.");
                snprintf(a->detalle, sizeof a->detalle, "%s %s dos veces: %s",
                         m1, lado == 0 ? "cobrado" : "registrado", v[i].desc);
            } else if (lado == 0) {
                nueva_alarma(a, "solo_banco", "banco", &v[i], efecto,
                             v[i].monto < 0 ? "Registrar el cargo en contabilidad."
                                            : "Identificar el depósito y registrarlo.");
                snprintf(a->detalle, sizeof a->detalle, "%s en el banco, no en contabilidad: %s",
                         m1, v[i].desc);
            } else {
                nueva_alarma(a, "solo_contabilidad", "contabilidad", &v[i], efecto,
                             v[i].monto < 0 ? "Verificar si el pago o cheque ya se cobró."
                                            : "Verificar si el depósito se hizo de verdad.");
                snprintf(a->detalle, sizeof a->detalle, "%s en contabilidad, no en el banco: %s",
                         m1, v[i].desc);
            }
            v[i].usado = 1;
        }
    }
    return n;
}

static int por_fecha(const void *x, const void *y)
{
    const Alarma *a = x, *b = y;
    int r = strcmp(a->fecha, b->fecha);
    return r != 0 ? r : (a->mov_id > b->mov_id) - (a->mov_id < b->mov_id);
}

static const char *titulo(const char *tipo)
{
    if (strcmp(tipo, "monto_distinto") == 0) return "MONTO DISTINTO";
    if (strcmp(tipo, "duplicado") == 0)      return "DUPLICADO";
    if (strcmp(tipo, "solo_banco") == 0)     return "SOLO EN BANCO";
    return "SOLO EN CONTAB.";
}

/* Guarda las alarmas en la tabla (dentro de una transacción). */
static int guardar(sqlite3 *db, const Alarma *al, int n)
{
    const char *sql = "INSERT INTO alarmas (tipo, origen, mov_id, monto, detalle) "
                      "VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt *st = NULL;
    if (datos_iniciar(db) != 0)
        return -1;
    if (datos_ejecutar(db, "DELETE FROM alarmas;") != 0 ||
        sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        datos_cancelar(db);
        return -1;
    }
    for (int i = 0; i < n; i++) {
        sqlite3_reset(st);
        sqlite3_bind_text(st, 1, al[i].tipo, -1, SQLITE_STATIC);
        sqlite3_bind_text(st, 2, al[i].origen, -1, SQLITE_STATIC);
        sqlite3_bind_int64(st, 3, al[i].mov_id);
        sqlite3_bind_int64(st, 4, al[i].efecto);
        sqlite3_bind_text(st, 5, al[i].detalle, -1, SQLITE_STATIC);
        if (sqlite3_step(st) != SQLITE_DONE) {
            fprintf(stderr, "Error al guardar la alarma: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(st);
            datos_cancelar(db);
            return -1;
        }
    }
    sqlite3_finalize(st);
    return datos_confirmar(db);
}

/* Escribe las alarmas (en pantalla o en el archivo). */
static void escribir(FILE *f, const Alarma *al, int n, long long dif, long long explicado,
                     const char *cuando)
{
    char pesos[32];
    if (f != stdout)
        fprintf(f, "=== Conciliación del %s ===\n", cuando);

    if (n == 0) {
        fprintf(f, "%sTodo cuadra: no hay diferencias.%s\n", f == stdout ? VERDE : "",
                f == stdout ? NORMAL : "");
        return;
    }
    fprintf(f, "%s¡ALARMA! %d diferencia%s entre el banco y contabilidad%s\n\n",
            f == stdout ? ROJO : "", n, n == 1 ? "" : "s", f == stdout ? NORMAL : "");

    for (int i = 0; i < n; i++) {
        pesos_a_texto(al[i].efecto, pesos, sizeof pesos);
        fprintf(f, "%2d. %s%-15s%s %s  %-10s  efecto %s\n", i + 1,
                f == stdout ? ROJO : "", titulo(al[i].tipo), f == stdout ? NORMAL : "",
                al[i].fecha, al[i].ref, pesos);
        fprintf(f, "    %s\n", al[i].detalle);
        fprintf(f, "    %s-> %s%s\n", f == stdout ? AMARILLO : "", al[i].accion,
                f == stdout ? NORMAL : "");
    }

    pesos_a_texto(dif, pesos, sizeof pesos);
    fprintf(f, "\nDiferencia de saldos (banco - contabilidad): %s\n", pesos);
    if (explicado == dif) {
        fprintf(f, "Las %d alarmas explican toda la diferencia.\n", n);
    } else {
        char resto[32];
        pesos_a_texto(dif - explicado, resto, sizeof resto);
        fprintf(f, "Quedan %s sin explicar: revisar a mano.\n", resto);
    }
}

int reporte_ejecutar(void)
{
    sqlite3 *db = datos_abrir(RUTA_DB);
    if (db == NULL)
        return 1;

    if (datos_contar(db, "SELECT COUNT(*) FROM banco;") <= 0) {
        fprintf(stderr, "No hay movimientos cargados. Corre primero importar y cuadrar.\n");
        datos_cerrar(db);
        return 1;
    }
    if (!datos_esta_cuadrado(db)) {
        fprintf(stderr, "Todavía no se ha cuadrado. Corre primero: ./conciliar cuadrar\n");
        datos_cerrar(db);
        return 1;
    }

    /* Los vectores son grandes: van en memoria dinámica, no en la pila */
    Mov *b = malloc(MAX_MOV * sizeof *b);
    Mov *c = malloc(MAX_MOV * sizeof *c);
    Alarma *al = malloc(2 * MAX_MOV * sizeof *al);
    int res = 1;
    if (b == NULL || c == NULL || al == NULL) {
        fprintf(stderr, "Error: sin memoria\n");
        goto fin;
    }

    int nb = leer_sin_pareja(db, ORIGEN_BANCO, b, MAX_MOV);
    int nc = leer_sin_pareja(db, ORIGEN_CONTABILIDAD, c, MAX_MOV);
    if (nb < 0 || nc < 0)
        goto fin;
    int n = clasificar(db, b, nb, c, nc, al, 2 * MAX_MOV);
    if (n < 0) {
        fprintf(stderr, "Error al clasificar las diferencias\n");
        goto fin;
    }
    qsort(al, (size_t)n, sizeof *al, por_fecha);
    if (guardar(db, al, n) != 0)
        goto fin;

    long long dif = datos_contar(db,
        "SELECT (SELECT COALESCE(SUM(monto), 0) FROM banco) - "
        "(SELECT COALESCE(SUM(monto), 0) FROM contabilidad);");
    long long explicado = 0;
    for (int i = 0; i < n; i++)
        explicado += al[i].efecto;

    time_t ahora = time(NULL);
    struct tm tm;
    char cuando[32] = "?";
    if (localtime_r(&ahora, &tm) != NULL)
        strftime(cuando, sizeof cuando, "%Y-%m-%d %H:%M", &tm);

    con_color = isatty(STDOUT_FILENO);
    escribir(stdout, al, n, dif, explicado, cuando);

    /* Se agrega al final del archivo: queda el historial de cada conciliación */
    FILE *f = fopen(RUTA_ALARMAS, "a");
    if (f == NULL) {
        perror(RUTA_ALARMAS);
        goto fin;
    }
    escribir(f, al, n, dif, explicado, cuando);
    fputc('\n', f);
    if (fclose(f) != 0) {
        perror(RUTA_ALARMAS);
        goto fin;
    }
    printf("\nGuardado en %s\n", RUTA_ALARMAS);
    res = 0;

fin:
    free(b);
    free(c);
    free(al);
    datos_cerrar(db);
    return res;
}
