# conciliar — Conciliación bancaria automática (C11 + SQLite)

Proyecto final de Programación para Mecatrónicos (ITLA).

Compara los movimientos del **estado de cuenta del banco** con los del **sistema contable** de una pequeña empresa y avisa cuando algo no cuadra: cargos que no se registraron, pagos que el banco nunca procesó, montos mal digitados o movimientos duplicados.

## Requisitos (Ubuntu / WSL)

```bash
sudo apt install gcc make
```

SQLite va como amalgamation en `lib/sqlite/` (`sqlite3.c` y `sqlite3.h`).

## Compilar y usar

```bash
make
./conciliar iniciar
./conciliar importar datos/banco_noviembre.csv datos/contabilidad_noviembre.csv
./conciliar cuadrar
./conciliar reporte
```

| Subcomando | Etapa | Estado |
|---|---|---|
| `./conciliar iniciar` | 0 · Estructura y tablas | listo |
| `./conciliar estado` | 0 · Conteo de registros | listo |
| `./conciliar importar banco.csv conta.csv` | 1 · Importar CSV | listo |
| `./conciliar cuadrar` | 2 · Emparejar movimientos | listo |
| `./conciliar reporte` | 3 · Reporte y alarmas | listo |

## Formato de los archivos

Los dos archivos (banco y contabilidad) usan las mismas cuatro columnas. La primera línea puede ser el encabezado:

```csv
fecha,referencia,descripcion,monto
2026-11-05,DEP-5512,Cobro factura Constructora Perez,75000.00
05/11/2026,T-2201,"Pago a Suplidora, SRL","-48,900.00"
```

- **fecha**: `AAAA-MM-DD` o `DD/MM/AAAA`.
- **referencia**: número de cheque, transferencia o factura. Puede ir vacía.
- **descripcion**: texto libre. Si lleva comas, va entre comillas.
- **monto**: positivo = entra dinero, negativo = sale. Acepta `1500.75`, `"1,500.75"` y `RD$1,500.75`.

Así salen de Excel con *Guardar como → CSV*.

## Datos de ejemplo

En `datos/` hay un mes de movimientos de una ferretería ficticia. Tienen errores puestos a propósito para probar las alarmas: una comisión del banco sin registrar, un cheque que no se ha cobrado, un monto mal digitado, una factura registrada dos veces y un depósito que el banco registró dos días después.

## Cómo se cuadra

Para cada movimiento del banco se busca su pareja en contabilidad con dos reglas, en este orden:

1. **Referencia**: misma referencia y mismo monto. Si hay varias, la de fecha más cercana (hasta 31 días).
2. **Monto y fecha**: mismo monto y a lo sumo **3 días** de diferencia, porque el banco a veces registra después. Solo si las referencias no se contradicen: si las dos tienen referencia y son distintas, no se emparejan.

La regla 1 se aplica a todos los movimientos antes de empezar con la 2, para que una coincidencia por monto no le quite la pareja a una por referencia. Cada movimiento se usa una sola vez.

Con los datos de ejemplo salen 21 parejas. Quedan 4 movimientos del banco y 3 de contabilidad sin pareja: son los errores puestos a propósito.

## Alarmas

`reporte` le pone un tipo a cada movimiento que quedó sin pareja y dice qué hacer:

| Alarma | Qué pasó | Qué hacer |
|---|---|---|
| MONTO DISTINTO | Misma referencia en los dos lados, pero otro monto | Revisar el comprobante y corregir el monto |
| DUPLICADO | Igual a otro movimiento que ya cuadró | Anular el registro repetido o reclamar al banco |
| SOLO EN BANCO | El banco lo tiene y contabilidad no | Registrar el cargo o identificar el depósito |
| SOLO EN CONTAB. | Contabilidad lo tiene y el banco no | Verificar si el cheque o pago ya se cobró |

Cada alarma lleva su **efecto**: cuánto aporta a la diferencia banco − contabilidad. Al final se comprueba que la suma de los efectos sea igual a la diferencia de saldos; si no, avisa cuánto queda sin explicar.

Las alarmas se muestran en rojo en la terminal, se guardan en la tabla `alarmas` y se agregan al final de `alarmas.txt` con la fecha y la hora, así queda el historial de cada conciliación.

Con los datos de ejemplo salen 6 alarmas que explican los RD$20,125.06 de diferencia:

```
 1. MONTO DISTINTO  2026-11-12  T-2215      efecto -RD$11,205.00
 2. DUPLICADO       2026-11-14  FAC-3307    efecto RD$17,300.00
 3. SOLO EN BANCO   2026-11-19  TRF-8841    efecto RD$6,200.00
 4. SOLO EN CONTAB. 2026-11-27  CK-1048     efecto RD$8,500.00
 5. SOLO EN BANCO   2026-11-30  COM-1130    efecto -RD$350.00
 6. SOLO EN BANCO   2026-11-30  ITB-1130    efecto -RD$319.94
```

## Base de datos

- `banco` y `contabilidad`: fecha, referencia, descripción y monto de cada movimiento.
- `conciliacion`: qué movimiento del banco va con cuál de contabilidad. `UNIQUE` en ambos lados para que cada movimiento se use una sola vez.
- `alarmas`: las diferencias encontradas, con su tipo y su efecto.
- `estado`: si los movimientos cargados ya se cuadraron (`reporte` lo exige).

## Decisiones

- **Montos en centavos como enteros** (RD$1,500.75 → `150075`). Con `double` aparecen errores de redondeo, y en dinero un centavo de diferencia sería una alarma falsa. Positivo = entra dinero, negativo = sale.
- **Importar en una sola transacción**: se borra el mes anterior y se cargan los dos archivos. Si un archivo no existe o no tiene ningún movimiento válido, `ROLLBACK` y la base queda como estaba.
- **Líneas malas se informan y se saltan**: fecha inválida, monto inválido o en cero, o faltan columnas. Se indica el número de línea para poder corregirla en Excel.
- **CSV con comillas**: un campo entre comillas puede llevar comas (`"Pago a Suplidora, SRL"`). También se quita el BOM y el `\r` que deja Excel en Windows.
- **`cuadrar` se puede repetir**: empieza de cero cada vez, dentro de una transacción.
- **`dias_dif` = fecha del banco − fecha de contabilidad**: positivo significa que el banco lo registró después.
- **Índices** en `contabilidad (monto, fecha)` y `(referencia)`, porque la búsqueda de parejas filtra por esas columnas.
