/*********************************************************/
/*           Programación para mecatrónicos               */
/*  Nombre:    Bienderl Gonzalez                          */
/*  Matricula: 2024-1302                                  */
/*  Seccion:   Miercoles                                  */
/*  Practica:  Proyecto Final - Conciliacion Bancaria     */
/*  Fecha:     08/12/2026                                 */
/*  Link Practica: https://github.com/gonzalezbienderl01-arch/conciliacion-bancaria */
/*********************************************************/

/* cuadrar.h - etapa 2: emparejar los movimientos del banco con los de contabilidad */
#ifndef CUADRAR_H
#define CUADRAR_H

/* Empareja los movimientos cargados y guarda las parejas en la tabla
   conciliacion. Se puede correr varias veces: empieza de cero cada vez.
   Devuelve 0 si todo va bien, 1 si hubo un error. */
int cuadrar_ejecutar(void);

#endif
