/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* importar.c - etapa 1: cargar los CSV del banco y de contabilidad
 *
 * Formato de cada archivo (la primera línea puede ser el encabezado):
 *     fecha,referencia,descripcion,monto
 *     2026-11-03,DEP-5521,Depósito cliente Pérez,"25,000.00"
 * - fecha: AAAA-MM-DD o DD/MM/AAAA
 * - referencia: número de cheque, transferencia o factura (puede ir vacía)
 * - monto: positivo = entra dinero, negativo = sale dinero
 */
#include "importar.h"
#include "csv.h"
#include "datos.h"

#include <stdio.h>
#include <string.h>

#define MAX_AVISOS 10   /* líneas malas que se muestran por archivo */

typedef struct {
    int leidas;     /* líneas con datos (sin contar encabezado ni vacías) */
    int cargadas;
    int malas;
    long long suma; /* suma de montos cargados, en centavos */
} Resumen;

/* Escribe centavos como RD$ con comas: -1234567 -> -RD$12,345.67 */
static void formato_pesos(long long c, char *dst, size_t n)
{
    char dig[24];
    long long a = c < 0 ? -c : c;
    snprintf(dig, sizeof dig, "%lld", a / 100);

    char con_comas[32];
    size_t len = strlen(dig), k = 0;
    for (size_t i = 0; i < len; i++) {
        if (i > 0 && (len - i) % 3 == 0)
            con_comas[k++] = ',';
        con_comas[k++] = dig[i];
    }
    con_comas[k] = '\0';
    snprintf(dst, n, "%sRD$%s.%02lld", c < 0 ? "-" : "", con_comas, a % 100);
}

static void aviso(const char *archivo, int linea, const char *motivo, Resumen *r)
{
    r->malas++;
    if (r->malas <= MAX_AVISOS)
        fprintf(stderr, "  %s, línea %d: %s (se salta)\n", archivo, linea, motivo);
    else if (r->malas == MAX_AVISOS + 1)
        fprintf(stderr, "  %s: hay más líneas malas, no se muestran todas\n", archivo);
}

/* Lee un archivo completo y guarda sus movimientos. Devuelve -1 si no se
   pudo abrir o si falló la base de datos; las líneas malas no son error. */
static int cargar_archivo(sqlite3 *db, const char *ruta, Origen origen, Resumen *r)
{
    FILE *f = fopen(ruta, "r");
    if (f == NULL) {
        perror(ruta);
        return -1;
    }

    char linea[CSV_MAX_LINEA];
    int num = 0;
    memset(r, 0, sizeof *r);

    while (fgets(linea, sizeof linea, f) != NULL) {
        num++;
        size_t len = strlen(linea);
        if (len == sizeof linea - 1 && linea[len - 1] != '\n') {
            aviso(ruta, num, "línea demasiado larga", r);
            int c;
            while ((c = fgetc(f)) != '\n' && c != EOF)
                ;                       /* descarta el resto de la línea */
            continue;
        }
        linea[strcspn(linea, "\r\n")] = '\0';

        /* Quita el BOM que Excel pone al inicio de los CSV en UTF-8 */
        char *p = linea;
        if (num == 1 && (unsigned char)p[0] == 0xEF &&
            (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
            p += 3;
        if (p[strspn(p, " \t,;")] == '\0')
            continue;                   /* línea vacía (o solo comas) */

        char *campos[CSV_MAX_CAMPOS];
        int n = csv_separar(p, campos, CSV_MAX_CAMPOS);

        char fecha[11];
        if (n < 4 || csv_normalizar_fecha(campos[0], fecha, sizeof fecha) != 0) {
            if (num == 1)
                continue;               /* era el encabezado */
            r->leidas++;
            aviso(ruta, num, n < 4 ? "faltan columnas" : "fecha inválida", r);
            continue;
        }
        r->leidas++;

        long long monto;
        if (csv_monto_a_centavos(campos[3], &monto) != 0) {
            aviso(ruta, num, "monto inválido", r);
            continue;
        }
        if (monto == 0) {
            aviso(ruta, num, "monto en cero", r);
            continue;
        }

        if (datos_insertar_movimiento(db, origen, fecha, campos[1], campos[2],
                                      monto, num) != 0) {
            fclose(f);
            return -1;
        }
        r->cargadas++;
        r->suma += monto;
    }
    int error = ferror(f);
    fclose(f);
    if (error) {
        fprintf(stderr, "Error al leer %s\n", ruta);
        return -1;
    }
    return 0;
}

static void mostrar(const char *nombre, const char *ruta, const Resumen *r)
{
    char suma[64];
    formato_pesos(r->suma, suma, sizeof suma);
    printf("%-13s %s\n", nombre, ruta);
    printf("  %d movimientos cargados", r->cargadas);
    if (r->malas > 0)
        printf(", %d líneas saltadas", r->malas);
    printf("\n  Saldo neto: %s\n", suma);
}

int importar_ejecutar(const char *ruta_banco, const char *ruta_conta)
{
    sqlite3 *db = datos_abrir(RUTA_DB);
    if (db == NULL)
        return 1;

    Resumen rb, rc;
    int ok = datos_iniciar(db) == 0 &&
             datos_vaciar(db) == 0 &&
             cargar_archivo(db, ruta_banco, ORIGEN_BANCO, &rb) == 0 &&
             cargar_archivo(db, ruta_conta, ORIGEN_CONTABILIDAD, &rc) == 0;

    if (ok && (rb.cargadas == 0 || rc.cargadas == 0)) {
        fprintf(stderr, "Error: %s no tiene ningún movimiento válido\n",
                rb.cargadas == 0 ? ruta_banco : ruta_conta);
        ok = 0;
    }

    if (!ok || datos_confirmar(db) != 0) {
        datos_cancelar(db);     /* la base queda como estaba antes */
        datos_cerrar(db);
        fprintf(stderr, "No se importó nada.\n");
        return 1;
    }
    datos_cerrar(db);

    mostrar("Banco:", ruta_banco, &rb);
    mostrar("Contabilidad:", ruta_conta, &rc);
    if (rb.suma != rc.suma) {
        char dif[64];
        formato_pesos(rb.suma - rc.suma, dif, sizeof dif);
        printf("Diferencia de saldos (banco - contabilidad): %s\n", dif);
    } else {
        printf("Los saldos netos coinciden.\n");
    }
    printf("Siguiente paso: ./conciliar cuadrar\n");
    return 0;
}
