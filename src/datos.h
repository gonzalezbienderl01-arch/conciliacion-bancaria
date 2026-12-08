/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     08/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* datos.h - base de datos conciliacion.db (SQLite) */
#ifndef DATOS_H
#define DATOS_H

#include "sqlite3.h"

#define RUTA_DB "conciliacion.db"

/* Abre (o crea) la base, activa WAL y crea las tablas si no existen.
   Devuelve NULL si algo falla. */
sqlite3 *datos_abrir(const char *ruta);
void     datos_cerrar(sqlite3 *db);

/* Ejecuta SQL fijo (sin datos del usuario). Devuelve 0 si va bien. */
int datos_ejecutar(sqlite3 *db, const char *sql);

/* Devuelve el resultado de un SELECT COUNT(*) ... o -1 si hay error. */
long long datos_contar(sqlite3 *db, const char *sql);

/* De dónde viene un movimiento. */
typedef enum { ORIGEN_BANCO, ORIGEN_CONTABILIDAD } Origen;

/* Transacciones: BEGIN / COMMIT / ROLLBACK. Devuelven 0 si van bien. */
int datos_iniciar(sqlite3 *db);
int datos_confirmar(sqlite3 *db);
int datos_cancelar(sqlite3 *db);

/* Borra todos los movimientos, parejas y alarmas, para cargar un mes nuevo. */
int datos_vaciar(sqlite3 *db);

/* Anota que los movimientos ya se cuadraron, y lo consulta (1 = sí). */
int datos_marcar_cuadrado(sqlite3 *db);
int datos_esta_cuadrado(sqlite3 *db);

/* Guarda un movimiento. monto va en centavos. Devuelve 0 si va bien. */
int datos_insertar_movimiento(sqlite3 *db, Origen origen, const char *fecha,
                              const char *referencia, const char *descripcion,
                              long long monto, int linea);

#endif
