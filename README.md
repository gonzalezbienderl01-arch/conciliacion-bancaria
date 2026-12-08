# conciliar — Conciliación bancaria automática (C11 + SQLite)

Proyecto final de **Programación para Mecatrónicos** (ITLA).

Compara los movimientos del **estado de cuenta del banco** con los del **sistema contable** de una pequeña empresa y da la **alarma** cuando algo no cuadra: cargos que nadie registró, cheques que el banco no ha cobrado, montos mal digitados o movimientos registrados dos veces.

## El problema

Las pequeñas empresas revisan a mano, línea por línea, que lo registrado en contabilidad coincida con el banco. Esa revisión (la conciliación bancaria) es lenta y es fácil que se escape un error. Este programa la hace en segundos y explica cada diferencia.

## Requisitos (Ubuntu / WSL)

```bash
sudo apt install gcc make
```

SQLite va incluido como amalgamation en `lib/sqlite/` (`sqlite3.c` y `sqlite3.h`); no hay que instalarlo.

## Uso rápido

```bash
make          # compila (la primera vez tarda ~30 s por SQLite)
make demo     # corre todo con los datos de ejemplo
make test     # corre las pruebas automáticas
```

Paso a paso:

```bash
./conciliar importar datos/banco_noviembre.csv datos/contabilidad_noviembre.csv
./conciliar cuadrar
./conciliar reporte
```

| Subcomando | Qué hace |
|---|---|
| `iniciar` | Crea `conciliacion.db` con sus tablas |
| `importar <banco.csv> <conta.csv>` | Carga los movimientos (borra los del mes anterior) |
| `cuadrar` | Empareja los movimientos del banco con los de contabilidad |
| `reporte` | Explica cada diferencia, da la alarma y la guarda en `alarmas.txt` |
| `estado` | Cuántos movimientos, parejas y alarmas hay |

## Formato de los archivos

Los dos archivos usan las mismas cuatro columnas. La primera línea puede ser el encabezado:

```csv
fecha,referencia,descripcion,monto
2026-11-05,DEP-5512,Cobro factura Constructora Perez,75000.00
05/11/2026,T-2201,"Pago a Suplidora, SRL","-48,900.00"
```

- **fecha**: `AAAA-MM-DD` o `DD/MM/AAAA`.
- **referencia**: número de cheque, transferencia o factura. Puede ir vacía.
- **descripcion**: texto libre. Si lleva comas, va entre comillas.
- **monto**: positivo = entra dinero, negativo = sale. Acepta `1500.75`, `"1,500.75"` y `RD$1,500.75`.

Así salen de Excel con *Guardar como → CSV*. Las líneas con fecha o monto inválidos se informan con su número de línea y se saltan.

## Cómo se cuadra

Para cada movimiento del banco se busca su pareja en contabilidad con dos reglas, en este orden:

1. **Referencia**: misma referencia y mismo monto. Si hay varias, la de fecha más cercana (hasta 31 días).
2. **Monto y fecha**: mismo monto y a lo sumo **3 días** de diferencia, porque el banco a veces registra después. Solo si las referencias no se contradicen.

La regla 1 se aplica a todos los movimientos antes de empezar con la 2, para que una coincidencia por monto no le quite la pareja a una por referencia. Cada movimiento se usa una sola vez.

## Alarmas

| Alarma | Qué pasó | Qué hacer |
|---|---|---|
| MONTO DISTINTO | Misma referencia en los dos lados, pero otro monto | Revisar el comprobante y corregir el monto |
| DUPLICADO | Igual a otro movimiento que ya cuadró | Anular el registro repetido o reclamar al banco |
| SOLO EN BANCO | El banco lo tiene y contabilidad no | Registrar el cargo o identificar el depósito |
| SOLO EN CONTAB. | Contabilidad lo tiene y el banco no | Verificar si el cheque o pago ya se cobró |

Cada alarma lleva su **efecto**: cuánto aporta a la diferencia banco − contabilidad. Al final se comprueba que la suma de los efectos sea igual a la diferencia de saldos; si no, avisa cuánto queda sin explicar. Las alarmas salen en rojo en la terminal, se guardan en la tabla `alarmas` y se agregan a `alarmas.txt` con fecha y hora.

## Datos de ejemplo

`datos/` tiene un mes de movimientos de una ferretería ficticia, con errores puestos a propósito. `make demo` da:

```
¡ALARMA! 6 diferencias entre el banco y contabilidad

 1. MONTO DISTINTO  2026-11-12  T-2215      efecto -RD$11,205.00
 2. DUPLICADO       2026-11-14  FAC-3307    efecto RD$17,300.00
 3. SOLO EN BANCO   2026-11-19  TRF-8841    efecto RD$6,200.00
 4. SOLO EN CONTAB. 2026-11-27  CK-1048     efecto RD$8,500.00
 5. SOLO EN BANCO   2026-11-30  COM-1130    efecto -RD$350.00
 6. SOLO EN BANCO   2026-11-30  ITB-1130    efecto -RD$319.94

Diferencia de saldos (banco - contabilidad): RD$20,125.06
Las 6 alarmas explican toda la diferencia.
```

## Pruebas

`make test` corre 52 pruebas:

- **`pruebas/test_csv.c`** (29): montos, fechas, comillas y formato en pesos.
- **`pruebas/pruebas.sh`** (23): el programa completo en una carpeta temporal (no toca la base real): los datos de ejemplo, cuadrar dos veces, archivo inexistente, todo cuadra, líneas malas, la regla de los 3 días y referencias que se contradicen.

## Estructura

```
src/main.c        lee argv y llama al subcomando
src/csv.c/.h      separar líneas CSV, montos a centavos, fechas, pesos a texto
src/datos.c/.h    SQLite: tablas, transacciones, guardar movimientos
src/importar.c/.h etapa 1: cargar los dos archivos
src/cuadrar.c/.h  etapa 2: emparejar movimientos
src/reporte.c/.h  etapa 3: clasificar diferencias y dar la alarma
pruebas/          pruebas automáticas
datos/            datos de ejemplo
```

## Base de datos

- `banco` y `contabilidad`: fecha, referencia, descripción, monto (centavos) y línea del CSV de origen.
- `conciliacion`: qué movimiento del banco va con cuál de contabilidad, con qué regla y cuántos días de diferencia. `UNIQUE` en ambos lados: cada movimiento se usa una sola vez.
- `alarmas`: las diferencias encontradas, con su tipo y su efecto.
- `estado`: si los movimientos cargados ya se cuadraron (`reporte` lo exige).

## Decisiones

- **Montos en centavos como enteros** (RD$1,500.75 → `150075`). Con `double` aparecen errores de redondeo, y en dinero un centavo de diferencia sería una alarma falsa.
- **Todo en transacciones**: si un archivo no existe o falla algo a mitad, `ROLLBACK` y la base queda como estaba.
- **Sentencias preparadas** (`?` + `bind`) para todo dato que viene de un archivo.
- **Índices** en `contabilidad (monto, fecha)` y `(referencia)`, porque la búsqueda de parejas filtra por esas columnas.
- **`cuadrar` y `reporte` se pueden repetir**: empiezan de cero cada vez.
- **Sin libcurl**: todo ocurre en la computadora, sin internet.

## Mejoras posibles

- Leer archivos de Excel (`.xlsx`) directamente.
- Enviar las alarmas al celular (Telegram) con libcurl.
- Aprender el formato de columnas de cada banco para no tener que reordenarlas.
