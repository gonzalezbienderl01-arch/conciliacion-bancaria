/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     08/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* importar.h - etapa 1: cargar los CSV del banco y de contabilidad */
#ifndef IMPORTAR_H
#define IMPORTAR_H

/* Borra lo cargado antes y carga los dos archivos en una sola transacción.
   Las líneas con datos malos se informan y se saltan.
   Devuelve 0 si todo va bien, 1 si hubo un error que impidió cargar. */
int importar_ejecutar(const char *ruta_banco, const char *ruta_conta);

#endif
