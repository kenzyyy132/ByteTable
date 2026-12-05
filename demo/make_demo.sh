#!/usr/bin/env bash
# Rebuild the generated demo files with the real ByteTable CLI.
#   make core && bash demo/make_demo.sh
# students.csv and students_invalid.csv are written by hand; everything else
# here is generated, so the demo always matches the current engine.
set -euo pipefail
cd "$(dirname "$0")/.."
CLI=./build/bytetable
[ -x "$CLI" ] || { echo "build the CLI first: make core" >&2; exit 1; }

STUDENTS_SCHEMA="student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32"
SALES_SCHEMA="order_id:int32,customer_id:int32,product_code:int32,quantity:int32,unit_price_piastres:int32,total_piastres:int32,city:string,channel:string"

# 1) sales_large.csv: 10,000 orders, deterministic (fixed LCG, no randomness),
#    Park-Miller LCG (exact in awk arithmetic). Many large integers, so here
#    the binary file is SMALLER than the CSV.
awk 'BEGIN {
    split("Cairo Giza Alexandria Mansoura Tanta Zagazig Ismailia Asyut Luxor Aswan", city, " ");
    split("online store phone", channel, " ");
    seed = 20261216;
    print "order_id,customer_id,product_code,quantity,unit_price_piastres,total_piastres,city,channel";
    for (i = 1; i <= 10000; i++) {
        seed = (seed * 16807) % 2147483647; cust  = 500000 + seed % 400000;
        seed = (seed * 16807) % 2147483647; prod  = 1000 + seed % 9000;
        seed = (seed * 16807) % 2147483647; qty   = 1 + seed % 20;
        seed = (seed * 16807) % 2147483647; price = 1500 + seed % 248500;
        seed = (seed * 16807) % 2147483647; c = 1 + seed % 10;
        seed = (seed * 16807) % 2147483647; ch = 1 + seed % 3;
        printf "%d,%d,%d,%d,%d,%d,%s,%s\n", 100000000 + i, cust, prod, qty, price, qty * price, city[c], channel[ch];
    }
}' > demo/sales_large.csv

# 2) students.btbl: a valid binary table made by the real converter.
"$CLI" convert demo/students.csv demo/students.btbl --schema "$STUDENTS_SCHEMA" > /dev/null

# 3) students_corrupted.btbl: the same file with its last 9 bytes cut off
#    (as if a copy was interrupted). The header still promises 12 records.
size=$(stat -c %s demo/students.btbl)
head -c $((size - 9)) demo/students.btbl > demo/students_corrupted.btbl

# Sanity checks (the script stops if any of them behaves unexpectedly).
"$CLI" validate demo/students.csv --schema "$STUDENTS_SCHEMA" > /dev/null
"$CLI" validate demo/sales_large.csv --schema "$SALES_SCHEMA" > /dev/null
! "$CLI" validate demo/students_invalid.csv --schema "$STUDENTS_SCHEMA" > /dev/null 2>&1
! "$CLI" read demo/students_corrupted.btbl > /dev/null 2>&1
ls -l demo/*.csv demo/*.btbl
