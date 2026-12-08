/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* datos.c - creación y acceso a conciliacion.db
 *
 * Los montos se guardan en CENTAVOS como enteros (RD$1,500.75 -> 150075).
 * Con double aparecen errores de redondeo, y en dinero un centavo de
 * diferencia ya sería una alarma falsa.
 * Signo del monto: positivo = entra dinero, negativo = sale dinero.
 */
#include "datos.h"

#include <stdio.h>

static const char *ESQUEMA =
    /* Movimientos del estado de cuenta del banco */
    "CREATE TABLE IF NOT EXISTS banco ("
    "  id          INTEGER PRIMARY KEY,"
    "  fecha       TEXT    NOT NULL,"            /* AAAA-MM-DD */
    "  referencia  TEXT,"
    "  descripcion TEXT,"
    "  monto       INTEGER NOT NULL,"            /* centavos */
    "  linea       INTEGER NOT NULL,"            /* línea del CSV de origen */
    "  conciliado  INTEGER NOT NULL DEFAULT 0 CHECK (conciliado IN (0, 1)));"
    /* Movimientos registrados en el sistema contable */
    "CREATE TABLE IF NOT EXISTS contabilidad ("
    "  id          INTEGER PRIMARY KEY,"
    "  fecha       TEXT    NOT NULL,"
    "  referencia  TEXT,"
    "  descripcion TEXT,"
    "  monto       INTEGER NOT NULL,"
    "  linea       INTEGER NOT NULL,"
    "  conciliado  INTEGER NOT NULL DEFAULT 0 CHECK (conciliado IN (0, 1)));"
    /* Parejas banco <-> contabilidad. UNIQUE: cada movimiento se usa una vez */
    "CREATE TABLE IF NOT EXISTS conciliacion ("
    "  id        INTEGER PRIMARY KEY,"
    "  banco_id  INTEGER NOT NULL UNIQUE REFERENCES banco(id),"
    "  conta_id  INTEGER NOT NULL UNIQUE REFERENCES contabilidad(id),"
    "  regla     TEXT    NOT NULL,"              /* 'referencia' o 'monto_fecha' */
    "  dias_dif  INTEGER NOT NULL);"
    /* Diferencias encontradas */
    "CREATE TABLE IF NOT EXISTS alarmas ("
    "  id        INTEGER PRIMARY KEY,"
    "  tipo      TEXT    NOT NULL,"
    "  origen    TEXT    NOT NULL,"              /* 'banco' o 'contabilidad' */
    "  mov_id    INTEGER NOT NULL,"
    "  monto     INTEGER NOT NULL,"
    "  detalle   TEXT    NOT NULL,"
    "  creada    TEXT    NOT NULL DEFAULT (datetime('now', 'localtime')));"
    /* Marca si los movimientos cargados ya se cuadraron (1) o no (0) */
    "CREATE TABLE IF NOT EXISTS estado ("
    "  clave TEXT PRIMARY KEY,"
    "  valor INTEGER NOT NULL);"
    /* Índices: la búsqueda de parejas filtra por monto y por referencia */
    "CREATE INDEX IF NOT EXISTS idx_conta_monto ON contabilidad (monto, fecha);"
    "CREATE INDEX IF NOT EXISTS idx_conta_ref   ON contabilidad (referencia);";

int datos_ejecutar(sqlite3 *db, const char *sql)
{
    char *err = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
        fprintf(stderr, "Error SQLite: %s\n", err ? err : sqlite3_errmsg(db));
        sqlite3_free(err);
        return -1;
    }
    return 0;
}

sqlite3 *datos_abrir(const char *ruta)
{
    sqlite3 *db = NULL;
    if (sqlite3_open(ruta, &db) != SQLITE_OK) {
        fprintf(stderr, "Error al abrir %s: %s\n", ruta, sqlite3_errmsg(db));
        sqlite3_close(db);
        return NULL;
    }
    sqlite3_busy_timeout(db, 2000);
    if (datos_ejecutar(db, "PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON;") != 0 ||
        datos_ejecutar(db, ESQUEMA) != 0) {
        sqlite3_close(db);
        return NULL;
    }
    return db;
}

void datos_cerrar(sqlite3 *db)
{
    sqlite3_close(db);   /* acepta NULL */
}

long long datos_contar(sqlite3 *db, const char *sql)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    long long n = -1;
    if (sqlite3_step(st) == SQLITE_ROW)
        n = sqlite3_column_int64(st, 0);
    sqlite3_finalize(st);
    return n;
}

int datos_iniciar(sqlite3 *db)   { return datos_ejecutar(db, "BEGIN;"); }
int datos_confirmar(sqlite3 *db) { return datos_ejecutar(db, "COMMIT;"); }
int datos_cancelar(sqlite3 *db)  { return datos_ejecutar(db, "ROLLBACK;"); }

int datos_vaciar(sqlite3 *db)
{
    /* Primero las tablas que apuntan a otras (claves foráneas) */
    return datos_ejecutar(db,
        "DELETE FROM alarmas;"
        "DELETE FROM conciliacion;"
        "DELETE FROM banco;"
        "DELETE FROM contabilidad;"
        "INSERT OR REPLACE INTO estado (clave, valor) VALUES ('cuadrado', 0);");
}

int datos_marcar_cuadrado(sqlite3 *db)
{
    return datos_ejecutar(db,
        "INSERT OR REPLACE INTO estado (clave, valor) VALUES ('cuadrado', 1);");
}

int datos_esta_cuadrado(sqlite3 *db)
{
    return datos_contar(db,
        "SELECT COUNT(*) FROM estado WHERE clave = 'cuadrado' AND valor = 1;") > 0;
}

int datos_insertar_movimiento(sqlite3 *db, Origen origen, const char *fecha,
                              const char *referencia, const char *descripcion,
                              long long monto, int linea)
{
    /* El nombre de una tabla no se puede pasar con '?', por eso hay dos
       sentencias fijas y se elige una según el origen. */
    const char *sql = (origen == ORIGEN_BANCO)
        ? "INSERT INTO banco (fecha, referencia, descripcion, monto, linea) VALUES (?, ?, ?, ?, ?);"
        : "INSERT INTO contabilidad (fecha, referencia, descripcion, monto, linea) VALUES (?, ?, ?, ?, ?);";

    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) {
        fprintf(stderr, "Error al preparar: %s\n", sqlite3_errmsg(db));
        return -1;
    }
    sqlite3_bind_text(st, 1, fecha, -1, SQLITE_STATIC);
    if (referencia[0] != '\0')
        sqlite3_bind_text(st, 2, referencia, -1, SQLITE_STATIC);
    else
        sqlite3_bind_null(st, 2);          /* sin referencia: NULL, no "" */
    sqlite3_bind_text(st, 3, descripcion, -1, SQLITE_STATIC);
    sqlite3_bind_int64(st, 4, monto);
    sqlite3_bind_int(st, 5, linea);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "Error al guardar la línea %d: %s\n", linea, sqlite3_errmsg(db));
        return -1;
    }
    return 0;
}
