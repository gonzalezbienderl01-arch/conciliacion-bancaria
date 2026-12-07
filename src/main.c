/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* main.c - lee argv y llama al subcomando */
#include <stdio.h>
#include <string.h>

#include "datos.h"
#include "importar.h"
#include "cuadrar.h"

/* Etapa 0: crea la base y las tablas. */
static int cmd_iniciar(void)
{
    sqlite3 *db = datos_abrir(RUTA_DB);
    if (db == NULL)
        return 1;
    datos_cerrar(db);
    printf("Base %s lista con las tablas: banco, contabilidad, conciliacion, alarmas.\n",
           RUTA_DB);
    return 0;
}

/* Muestra cuántos registros hay en cada tabla. */
static int cmd_estado(void)
{
    sqlite3 *db = datos_abrir(RUTA_DB);
    if (db == NULL)
        return 1;
    printf("Movimientos del banco:        %lld\n",
           datos_contar(db, "SELECT COUNT(*) FROM banco;"));
    printf("Movimientos de contabilidad:  %lld\n",
           datos_contar(db, "SELECT COUNT(*) FROM contabilidad;"));
    printf("Parejas conciliadas:          %lld\n",
           datos_contar(db, "SELECT COUNT(*) FROM conciliacion;"));
    printf("Alarmas:                      %lld\n",
           datos_contar(db, "SELECT COUNT(*) FROM alarmas;"));
    datos_cerrar(db);
    return 0;
}

static void uso(const char *prog)
{
    fprintf(stderr,
            "Uso: %s <subcomando>\n"
            "  iniciar                         crea conciliacion.db y sus tablas\n"
            "  estado                          muestra cuántos registros hay\n"
            "  importar <banco.csv> <conta.csv> carga los movimientos (borra los anteriores)\n"
            "  cuadrar                         empareja los movimientos del banco y contabilidad\n"
            "  reporte                         (etapa 3, pendiente)\n", prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        uso(argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "iniciar") == 0)
        return cmd_iniciar();
    if (strcmp(argv[1], "estado") == 0)
        return cmd_estado();
    if (strcmp(argv[1], "importar") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Uso: %s importar <banco.csv> <contabilidad.csv>\n", argv[0]);
            return 1;
        }
        return importar_ejecutar(argv[2], argv[3]);
    }
    if (strcmp(argv[1], "cuadrar") == 0)
        return cuadrar_ejecutar();
    if (strcmp(argv[1], "reporte") == 0) {
        fprintf(stderr, "'%s' todavía no está implementado.\n", argv[1]);
        return 1;
    }
    uso(argv[0]);
    return 1;
}
