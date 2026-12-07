/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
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

#endif
