#!/bin/sh
# pruebas.sh - pruebas de punta a punta del programa conciliar.
# Corre en una carpeta temporal para no tocar la base de datos real.

PROG="$(pwd)/conciliar"
DATOS="$(pwd)/datos"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
cd "$TMP" || exit 1

bien=0
mal=0

revisar() {   # revisar "descripción" condición...
    desc=$1
    shift
    if "$@"; then
        bien=$((bien + 1))
    else
        mal=$((mal + 1))
        echo "  FALLA: $desc"
    fi
}
contiene() { grep -q -- "$2" "$1"; }

# 1. Los datos de ejemplo de la ferretería
"$PROG" importar "$DATOS/banco_noviembre.csv" "$DATOS/contabilidad_noviembre.csv" > s1.txt 2>&1
revisar "importar los datos de ejemplo" [ $? -eq 0 ]
revisar "25 movimientos del banco" contiene s1.txt "25 movimientos cargados"
revisar "diferencia de RD\$20,125.06" contiene s1.txt "RD\$20,125.06"

"$PROG" reporte > s2.txt 2>&1
revisar "reporte exige cuadrar primero" [ $? -ne 0 ]

"$PROG" cuadrar > s3.txt 2>&1
revisar "cuadrar" [ $? -eq 0 ]
revisar "21 parejas" contiene s3.txt "Parejas encontradas: 21"

"$PROG" cuadrar > s4.txt 2>&1
revisar "cuadrar dos veces da lo mismo" cmp -s s3.txt s4.txt

"$PROG" reporte > s5.txt 2>&1
revisar "reporte" [ $? -eq 0 ]
revisar "6 alarmas" contiene s5.txt "6 diferencias"
revisar "las alarmas explican toda la diferencia" contiene s5.txt "explican toda la diferencia"
for tipo in "MONTO DISTINTO" "DUPLICADO" "SOLO EN BANCO" "SOLO EN CONTAB."; do
    revisar "alarma $tipo" contiene s5.txt "$tipo"
done
revisar "se guardó alarmas.txt" contiene alarmas.txt "=== Conciliación del"

# 2. Si un archivo no existe, la base queda como estaba
"$PROG" importar no_existe.csv "$DATOS/contabilidad_noviembre.csv" > s6.txt 2>&1
revisar "archivo inexistente da error" [ $? -ne 0 ]
"$PROG" estado > s7.txt 2>&1
revisar "la base no se borró" contiene s7.txt "Movimientos del banco:        25"

# 3. Cuando todo cuadra
printf 'fecha,referencia,descripcion,monto\n2026-11-01,A-1,venta,100\n02/11/2026,B-2,pago,"-1,250.50"\n' > b.csv
printf 'fecha,referencia,descripcion,monto\n2026-11-01,A-1,venta,100.00\n2026-11-02,B-2,pago,-1250.50\n' > c.csv
"$PROG" importar b.csv c.csv > /dev/null 2>&1 && "$PROG" cuadrar > /dev/null 2>&1
"$PROG" reporte > s8.txt 2>&1
revisar "todo cuadra" contiene s8.txt "Todo cuadra"

# 4. Líneas con datos malos se saltan sin detener la importación
printf 'fecha,referencia,descripcion,monto\n2026-11-01,A-1,bien,100\n31/11/2026,X,fecha mala,5\n2026-11-03,Y,monto malo,abc\n' > m.csv
"$PROG" importar m.csv c.csv > s9.txt 2>&1
revisar "importa aunque haya líneas malas" [ $? -eq 0 ]
revisar "avisa la fecha mala" contiene s9.txt "línea 3: fecha inválida"
revisar "avisa el monto malo" contiene s9.txt "línea 4: monto inválido"

# 5. Regla de los 3 días: sin referencia, mismo monto, hasta 3 días de diferencia
printf 'fecha,referencia,descripcion,monto\n2026-11-05,,deposito,500\n2026-11-20,,deposito,700\n' > d1.csv
printf 'fecha,referencia,descripcion,monto\n2026-11-03,,deposito,500\n2026-11-14,,deposito,700\n' > d2.csv
"$PROG" importar d1.csv d2.csv > /dev/null 2>&1
"$PROG" cuadrar > s10.txt 2>&1
revisar "empareja con 2 días de diferencia, no con 6" contiene s10.txt "Parejas encontradas: 1"

# 6. Referencias que se contradicen no se emparejan aunque el monto sea igual
printf 'fecha,referencia,descripcion,monto\n2026-11-05,X-1,pago,-300\n' > r1.csv
printf 'fecha,referencia,descripcion,monto\n2026-11-05,Y-9,pago,-300\n' > r2.csv
"$PROG" importar r1.csv r2.csv > /dev/null 2>&1
"$PROG" cuadrar > s11.txt 2>&1
revisar "no empareja referencias distintas" contiene s11.txt "Parejas encontradas: 0"

echo "Programa completo: $bien de $((bien + mal)) pruebas bien"
[ "$mal" -eq 0 ]
