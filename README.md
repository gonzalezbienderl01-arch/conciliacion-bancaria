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
./conciliar estado
```

| Subcomando | Etapa | Estado |
|---|---|---|
| `./conciliar iniciar` | 0 · Estructura y tablas | listo |
| `./conciliar estado` | 0 · Conteo de registros | listo |
| `./conciliar importar banco.csv conta.csv` | 1 · Importar CSV | pendiente |
| `./conciliar cuadrar` | 2 · Emparejar movimientos | pendiente |
| `./conciliar reporte` | 3 · Reporte y alarmas | pendiente |

## Base de datos

- `banco` y `contabilidad`: fecha, referencia, descripción y monto de cada movimiento.
- `conciliacion`: qué movimiento del banco va con cuál de contabilidad. `UNIQUE` en ambos lados para que cada movimiento se use una sola vez.
- `alarmas`: las diferencias encontradas.

## Decisiones

- **Montos en centavos como enteros** (RD$1,500.75 → `150075`). Con `double` aparecen errores de redondeo, y en dinero un centavo de diferencia sería una alarma falsa. Positivo = entra dinero, negativo = sale.
- **Índices** en `contabilidad (monto, fecha)` y `(referencia)`, porque la búsqueda de parejas filtra por esas columnas.
