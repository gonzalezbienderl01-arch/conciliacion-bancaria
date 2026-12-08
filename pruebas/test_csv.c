/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     08/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* test_csv.c - pruebas unitarias del lector de CSV (csv.c) */
#include "csv.h"

#include <stdio.h>
#include <string.h>

static int fallas = 0, total = 0;

static void revisar(int condicion, const char *que)
{
    total++;
    if (!condicion) {
        fallas++;
        printf("  FALLA: %s\n", que);
    }
}

static void monto(const char *txt, int valido, long long esperado)
{
    long long c = -1;
    int r = csv_monto_a_centavos(txt, &c);
    char que[96];
    snprintf(que, sizeof que, "monto [%s]", txt);
    revisar(valido ? (r == 0 && c == esperado) : (r != 0), que);
}

static void fecha(const char *txt, const char *esperada)
{
    char d[11] = "";
    int r = csv_normalizar_fecha(txt, d, sizeof d);
    char que[96];
    snprintf(que, sizeof que, "fecha [%s]", txt);
    revisar(esperada ? (r == 0 && strcmp(d, esperada) == 0) : (r != 0), que);
}

static void pesos(long long c, const char *esperado)
{
    char t[32];
    pesos_a_texto(c, t, sizeof t);
    char que[96];
    snprintf(que, sizeof que, "pesos %lld -> [%s]", c, esperado);
    revisar(strcmp(t, esperado) == 0, que);
}

int main(void)
{
    /* Montos: se guardan en centavos */
    monto("1500", 1, 150000);
    monto("1500.5", 1, 150050);
    monto("1500.75", 1, 150075);
    monto("-250.00", 1, -25000);
    monto("1,500.75", 1, 150075);
    monto("RD$1,500.75", 1, 150075);
    monto("-RD$2,000", 1, -200000);
    monto("RD$-35.10", 1, -3510);
    monto("0.07", 1, 7);
    monto("", 0, 0);
    monto("abc", 0, 0);
    monto("12x", 0, 0);
    monto("1.2.3", 0, 0);
    monto("1500.756", 0, 0);

    /* Fechas: AAAA-MM-DD o DD/MM/AAAA, siempre se guardan como AAAA-MM-DD */
    fecha("2026-11-03", "2026-11-03");
    fecha("03/11/2026", "2026-11-03");
    fecha("29/02/2024", "2024-02-29");
    fecha("29/02/2026", NULL);           /* 2026 no es bisiesto */
    fecha("31/04/2026", NULL);           /* abril tiene 30 días */
    fecha("2026-13-01", NULL);
    fecha("ayer", NULL);

    /* Separar campos: comillas, comas dentro de comillas y campos vacíos */
    char linea[] = "2026-11-05, T-1029 ,\"Pago a Suplidora, SRL\",\"-12,450.00\"";
    char *c[CSV_MAX_CAMPOS];
    int n = csv_separar(linea, c, CSV_MAX_CAMPOS);
    revisar(n == 4, "separar: 4 campos");
    revisar(n == 4 && strcmp(c[1], "T-1029") == 0, "separar: quita espacios");
    revisar(n == 4 && strcmp(c[2], "Pago a Suplidora, SRL") == 0, "separar: coma entre comillas");
    char vacios[] = "a,,c";
    n = csv_separar(vacios, c, CSV_MAX_CAMPOS);
    revisar(n == 3 && c[1][0] == '\0', "separar: campo vacío");

    /* Pesos con comas de miles */
    pesos(150075, "RD$1,500.75");
    pesos(-2012506, "-RD$20,125.06");
    pesos(5, "RD$0.05");
    pesos(100000000, "RD$1,000,000.00");

    printf("Lector CSV: %d de %d pruebas bien\n", total - fallas, total);
    return fallas == 0 ? 0 : 1;
}
