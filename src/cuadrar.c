/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* cuadrar.c - etapa 2: emparejar los movimientos del banco con los de contabilidad
 *
 * Se recorren los movimientos del banco en orden de fecha y, para cada uno,
 * se busca su pareja en contabilidad con dos reglas, en este orden:
 *
 *   1. REFERENCIA: misma referencia y mismo monto. Si hay varias, la de fecha
 *      más cercana. Es la coincidencia más segura.
 *   2. MONTO Y FECHA: mismo monto y a lo sumo DIAS_MARGEN días de diferencia
 *      (el banco a veces registra después). Solo si las referencias no se
 *      contradicen: si las dos tienen referencia y son distintas, no se emparejan.
 *
 * La regla 1 se aplica a TODOS los movimientos antes de empezar con la 2,
 * para que una coincidencia por monto no le "robe" la pareja a una por referencia.
 * Cada movimiento se usa una sola vez (UNIQUE en la tabla conciliacion).
 */
#include "cuadrar.h"
#include "datos.h"

#include <stdio.h>

#define DIAS_MARGEN      3    /* regla 2: diferencia máxima de días */
#define DIAS_MAX_REF    31    /* regla 1: aunque coincida la referencia, no más de un mes */

typedef struct {
    int por_referencia;
    int por_monto_fecha;
    int con_atraso;     /* parejas con fechas distintas */
} Conteo;

/* Busca la pareja de un movimiento del banco con la regla indicada.
   Devuelve el id en contabilidad, 0 si no hay pareja, -1 si hay error. */
static long long buscar_pareja(sqlite3 *db, sqlite3_stmt *st, long long banco_id)
{
    sqlite3_reset(st);
    sqlite3_bind_int64(st, 1, banco_id);
    int rc = sqlite3_step(st);
    if (rc == SQLITE_ROW)
        return sqlite3_column_int64(st, 0);
    if (rc == SQLITE_DONE)
        return 0;
    fprintf(stderr, "Error al buscar pareja: %s\n", sqlite3_errmsg(db));
    return -1;
}

/* Guarda la pareja y marca los dos movimientos como conciliados. */
static int guardar_pareja(sqlite3 *db, sqlite3_stmt *ins, sqlite3_stmt *marca_b,
                          sqlite3_stmt *marca_c, long long b, long long c,
                          const char *regla)
{
    sqlite3_reset(ins);
    sqlite3_bind_int64(ins, 1, b);
    sqlite3_bind_int64(ins, 2, c);
    sqlite3_bind_text(ins, 3, regla, -1, SQLITE_STATIC);
    sqlite3_reset(marca_b);
    sqlite3_bind_int64(marca_b, 1, b);
    sqlite3_reset(marca_c);
    sqlite3_bind_int64(marca_c, 1, c);

    if (sqlite3_step(ins) != SQLITE_DONE || sqlite3_step(marca_b) != SQLITE_DONE ||
        sqlite3_step(marca_c) != SQLITE_DONE) {
        fprintf(stderr, "Error al guardar la pareja: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    return 0;
}

/* Una pasada completa con una regla. Devuelve cuántas parejas hizo o -1. */
static int pasada(sqlite3 *db, const char *sql_buscar, const char *regla)
{
    const char *sql_banco =
        "SELECT id FROM banco WHERE conciliado = 0 ORDER BY fecha, id;";
    const char *sql_ins =
        "INSERT INTO conciliacion (banco_id, conta_id, regla, dias_dif) "
        "SELECT b.id, c.id, ?3, CAST(julianday(b.fecha) - julianday(c.fecha) AS INTEGER) "
        "FROM banco b, contabilidad c WHERE b.id = ?1 AND c.id = ?2;";
    const char *sql_mb = "UPDATE banco SET conciliado = 1 WHERE id = ?;";
    const char *sql_mc = "UPDATE contabilidad SET conciliado = 1 WHERE id = ?;";

    sqlite3_stmt *banco = NULL, *buscar = NULL, *ins = NULL, *mb = NULL, *mc = NULL;
    int parejas = -1;

    if (sqlite3_prepare_v2(db, sql_banco, -1, &banco, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql_buscar, -1, &buscar, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql_ins, -1, &ins, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql_mb, -1, &mb, NULL) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql_mc, -1, &mc, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar: %s\n", sqlite3_errmsg(db));
        goto fin;
    }

    /* Primero se leen los ids del banco y después se emparejan: así no se
       modifica la tabla mientras se recorre. */
    long long ids[4096];
    int n = 0, rc;
    while ((rc = sqlite3_step(banco)) == SQLITE_ROW) {
        if (n == (int)(sizeof ids / sizeof ids[0])) {
            fprintf(stderr, "Error: demasiados movimientos (máximo %d)\n", n);
            goto fin;
        }
        ids[n++] = sqlite3_column_int64(banco, 0);
    }
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al leer el banco: %s\n", sqlite3_errmsg(db));
        goto fin;
    }

    parejas = 0;
    for (int i = 0; i < n; i++) {
        long long c = buscar_pareja(db, buscar, ids[i]);
        if (c < 0) {
            parejas = -1;
            break;
        }
        if (c == 0)
            continue;
        if (guardar_pareja(db, ins, mb, mc, ids[i], c, regla) != 0) {
            parejas = -1;
            break;
        }
        parejas++;
    }

fin:
    sqlite3_finalize(banco);
    sqlite3_finalize(buscar);
    sqlite3_finalize(ins);
    sqlite3_finalize(mb);
    sqlite3_finalize(mc);
    return parejas;
}

/* Las dos reglas como consultas: reciben el id del banco y devuelven el id
   de la mejor pareja libre en contabilidad (la de fecha más cercana). */
#define STR2(x) #x
#define STR(x) STR2(x)

static const char *SQL_REGLA_REFERENCIA =
    "SELECT c.id FROM banco b JOIN contabilidad c "
    "  ON c.referencia = b.referencia AND c.monto = b.monto "
    "WHERE b.id = ?1 AND c.conciliado = 0 "
    "  AND abs(julianday(c.fecha) - julianday(b.fecha)) <= " STR(DIAS_MAX_REF) " "
    "ORDER BY abs(julianday(c.fecha) - julianday(b.fecha)), c.id LIMIT 1;";

static const char *SQL_REGLA_MONTO_FECHA =
    "SELECT c.id FROM banco b JOIN contabilidad c ON c.monto = b.monto "
    "WHERE b.id = ?1 AND c.conciliado = 0 "
    "  AND abs(julianday(c.fecha) - julianday(b.fecha)) <= " STR(DIAS_MARGEN) " "
    "  AND (b.referencia IS NULL OR c.referencia IS NULL OR b.referencia = c.referencia) "
    "ORDER BY abs(julianday(c.fecha) - julianday(b.fecha)), c.id LIMIT 1;";

int cuadrar_ejecutar(void)
{
    sqlite3 *db = datos_abrir(RUTA_DB);
    if (db == NULL)
        return 1;

    long long nb = datos_contar(db, "SELECT COUNT(*) FROM banco;");
    long long nc = datos_contar(db, "SELECT COUNT(*) FROM contabilidad;");
    if (nb <= 0 || nc <= 0) {
        fprintf(stderr, "No hay movimientos cargados. Corre primero:\n"
                        "  ./conciliar importar <banco.csv> <contabilidad.csv>\n");
        datos_cerrar(db);
        return 1;
    }

    Conteo k = {0, 0, 0};
    int ok = 0;

    if (datos_iniciar(db) == 0) {
        /* Empezar de cero: se puede cuadrar las veces que haga falta */
        int limpio = datos_ejecutar(db,
            "DELETE FROM alarmas; DELETE FROM conciliacion;"
            "UPDATE banco SET conciliado = 0;"
            "UPDATE contabilidad SET conciliado = 0;") == 0;

        if (limpio)
            k.por_referencia = pasada(db, SQL_REGLA_REFERENCIA, "referencia");
        if (limpio && k.por_referencia >= 0)
            k.por_monto_fecha = pasada(db, SQL_REGLA_MONTO_FECHA, "monto_fecha");

        ok = limpio && k.por_referencia >= 0 && k.por_monto_fecha >= 0 &&
             datos_marcar_cuadrado(db) == 0;
    }

    if (!ok || datos_confirmar(db) != 0) {
        datos_cancelar(db);
        datos_cerrar(db);
        fprintf(stderr, "No se pudo cuadrar; no se guardó nada.\n");
        return 1;
    }

    k.con_atraso = (int)datos_contar(db, "SELECT COUNT(*) FROM conciliacion WHERE dias_dif <> 0;");
    long long sb = datos_contar(db, "SELECT COUNT(*) FROM banco WHERE conciliado = 0;");
    long long sc = datos_contar(db, "SELECT COUNT(*) FROM contabilidad WHERE conciliado = 0;");
    datos_cerrar(db);

    int total = k.por_referencia + k.por_monto_fecha;
    printf("Parejas encontradas: %d\n", total);
    printf("  por referencia y monto:      %d\n", k.por_referencia);
    printf("  por monto y fecha (±%d días): %d\n", DIAS_MARGEN, k.por_monto_fecha);
    if (k.con_atraso > 0)
        printf("  (%d con fechas distintas entre banco y contabilidad)\n", k.con_atraso);
    printf("Sin pareja en el banco:        %lld de %lld\n", sb, nb);
    printf("Sin pareja en contabilidad:    %lld de %lld\n", sc, nc);
    if (sb == 0 && sc == 0)
        printf("Todo cuadra.\n");
    else
        printf("Siguiente paso: ./conciliar reporte\n");
    return 0;
}
