/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     01/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* csv.c - lectura de los archivos CSV del banco y de contabilidad */
#include "csv.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Quita espacios al inicio y al final. Devuelve el nuevo inicio. */
static char *recortar(char *s)
{
    while (isspace((unsigned char)*s))
        s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
    return s;
}

int csv_separar(char *linea, char *campos[], int max)
{
    int n = 0;
    char *p = linea;

    while (n < max) {
        char *inicio = p;
        char *escribir = p;
        int entre_comillas = 0;

        /* Recorre el campo copiando sobre sí mismo, para quitar las comillas
           y convertir "" (comilla escapada) en una sola comilla. */
        while (*p != '\0') {
            if (*p == '"') {
                if (entre_comillas && p[1] == '"') {
                    *escribir++ = '"';
                    p += 2;
                    continue;
                }
                entre_comillas = !entre_comillas;
                p++;
                continue;
            }
            if (*p == ',' && !entre_comillas)
                break;
            *escribir++ = *p++;
        }
        int habia_coma = (*p == ',');
        *escribir = '\0';
        campos[n++] = recortar(inicio);
        if (!habia_coma)
            break;
        p++;            /* salta la coma */
    }
    return n;
}

int csv_monto_a_centavos(const char *txt, long long *centavos)
{
    const char *p = txt;
    int negativo = 0;

    /* Acepta el signo antes o después de "RD$": -RD$1,500 o RD$-1,500 */
    while (*p == ' ')
        p++;
    if (*p == '-' || *p == '+')
        negativo = (*p++ == '-');
    if (strncmp(p, "RD$", 3) == 0)
        p += 3;
    else if (*p == '$')
        p++;
    if (!negativo && (*p == '-' || *p == '+'))
        negativo = (*p++ == '-');

    long long enteros = 0;
    int digitos = 0;
    for (; isdigit((unsigned char)*p) || *p == ','; p++) {
        if (*p == ',')
            continue;                       /* comas de los miles */
        if (enteros > 100000000000LL)       /* más de cien mil millones: absurdo */
            return -1;
        enteros = enteros * 10 + (*p - '0');
        digitos++;
    }

    long long decimales = 0;
    int ndec = 0;
    if (*p == '.') {
        p++;
        while (isdigit((unsigned char)*p) && ndec < 2) {
            decimales = decimales * 10 + (*p - '0');
            p++;
            ndec++;
        }
    }
    if (ndec == 1)
        decimales *= 10;                    /* 1500.5 = 1500.50 */
    while (*p == ' ')
        p++;

    if (*p != '\0' || (digitos == 0 && ndec == 0))
        return -1;                          /* sobró texto o no había número */

    long long total = enteros * 100 + decimales;
    *centavos = negativo ? -total : total;
    return 0;
}

static int es_bisiesto(int a)
{
    return (a % 4 == 0 && a % 100 != 0) || a % 400 == 0;
}

int csv_normalizar_fecha(const char *txt, char *dst, size_t n)
{
    int a, m, d;
    char sobra;

    if (sscanf(txt, "%4d-%2d-%2d%c", &a, &m, &d, &sobra) == 3) {
        /* AAAA-MM-DD */
    } else if (sscanf(txt, "%2d/%2d/%4d%c", &d, &m, &a, &sobra) == 3) {
        /* DD/MM/AAAA, como se escribe en República Dominicana */
    } else {
        return -1;
    }

    static const int dias_mes[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (a < 2000 || a > 2100 || m < 1 || m > 12 || d < 1)
        return -1;
    int max = dias_mes[m - 1] + (m == 2 && es_bisiesto(a));
    if (d > max)
        return -1;

    int k = snprintf(dst, n, "%04d-%02d-%02d", a, m, d);
    return (k == 10 && (size_t)k < n) ? 0 : -1;
}

void pesos_a_texto(long long c, char *dst, size_t n)
{
    char dig[24];
    long long a = c < 0 ? -c : c;
    snprintf(dig, sizeof dig, "%lld", a / 100);

    /* Pone una coma cada tres dígitos, contando desde la derecha */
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
