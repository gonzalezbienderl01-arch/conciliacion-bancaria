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
./conciliar estado
```

| Subcomando | Etapa | Estado |
|---|---|---|
| `./conciliar iniciar` | 0 · Estructura y tablas | listo |
| `./conciliar estado` | 0 · Conteo de registros | listo |
| `./conciliar importar banco.csv conta.csv` | 1 · Importar CSV | listo |
| `./conciliar cuadrar` | 2 · Emparejar movimientos | pendiente |
| `./conciliar reporte` | 3 · Reporte y alarmas | pendiente |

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

## Base de datos

- `banco` y `contabilidad`: fecha, referencia, descripción y monto de cada movimiento.
- `conciliacion`: qué movimiento del banco va con cuál de contabilidad. `UNIQUE` en ambos lados para que cada movimiento se use una sola vez.
- `alarmas`: las diferencias encontradas.

## Decisiones

- **Montos en centavos como enteros** (RD$1,500.75 → `150075`). Con `double` aparecen errores de redondeo, y en dinero un centavo de diferencia sería una alarma falsa. Positivo = entra dinero, negativo = sale.
- **Importar en una sola transacción**: se borra el mes anterior y se cargan los dos archivos. Si un archivo no existe o no tiene ningún movimiento válido, `ROLLBACK` y la base queda como estaba.
- **Líneas malas se informan y se saltan**: fecha inválida, monto inválido o en cero, o faltan columnas. Se indica el número de línea para poder corregirla en Excel.
- **CSV con comillas**: un campo entre comillas puede llevar comas (`"Pago a Suplidora, SRL"`). También se quita el BOM y el `\r` que deja Excel en Windows.
- **Índices** en `contabilidad (monto, fecha)` y `(referencia)`, porque la búsqueda de parejas filtra por esas columnas.
