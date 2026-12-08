/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     08/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* csv.h - lectura de los archivos CSV del banco y de contabilidad */
#ifndef CSV_H
#define CSV_H

#include <stddef.h>

#define CSV_MAX_CAMPOS 8
#define CSV_MAX_LINEA  1024

/* Separa una línea CSV en campos. Respeta comillas dobles ("a, b" es un
   solo campo) y quita los espacios de los extremos de cada campo.
   Modifica la línea. Devuelve cuántos campos encontró. */
int csv_separar(char *linea, char *campos[], int max);

/* Convierte un monto a centavos. Acepta 1500, 1500.5, 1500.75, -250.00,
   "1,500.75" y RD$1,500.75. Devuelve 0 si es válido, -1 si no. */
int csv_monto_a_centavos(const char *txt, long long *centavos);

/* Convierte una fecha AAAA-MM-DD o DD/MM/AAAA a AAAA-MM-DD en dst
   (al menos 11 bytes). Devuelve 0 si es válida, -1 si no. */
int csv_normalizar_fecha(const char *txt, char *dst, size_t n);

/* Escribe centavos como texto: -1234567 -> "-RD$12,345.67".
   dst debe tener al menos 32 bytes. */
void pesos_a_texto(long long centavos, char *dst, size_t n);

#endif
