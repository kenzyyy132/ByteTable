#!/usr/bin/env bash
# ByteTable benchmark: real end-to-end timings of the CLI on generated data.
#
#   bash bench/bench.sh                  # 7 timed runs per measurement
#   RUNS=11 SIZES="1000 10000" bash bench/bench.sh
#
# What it does
#   1. Builds the same sources twice: build/ (the normal "make" flags, -O0 -g)
#      and build-bench/ (the same flags plus -O2).
#   2. Generates deterministic CSV files (fixed-seed generator in awk, no
#      randomness, so every run uses identical bytes). Two data profiles:
#        sales     8 columns, large integers and city names (like demo/sales_large.csv)
#        readings  6 columns, small integers (0..99) and a 1-letter unit
#      All files stay inside the documented limits (64 MiB, 2,000,000 cells).
#   3. Times four commands on every file, RUNS times each after one warm-up run:
#        validate  CSV  -> typed table in memory (read file, parse, check every value)
#        convert   CSV  -> typed table -> .btbl on disk (temp file, fsync, rename)
#        info      BTBL -> typed table in memory (read file, decode every record)
#        read      BTBL -> typed table -> CSV text on stdout (sent to /dev/null)
#      Wall time is measured around the whole process (start-up included) and
#      the median and minimum are reported. "startup" times "bytetable --version"
#      as the fixed cost of starting a process. Peak memory is the maximum
#      resident set size from GNU time (/usr/bin/time -f %M), median of 3 runs.
#   4. Prints Markdown tables and keeps the raw numbers in $OUT/raw.tsv.
# Only build/ and build-bench/ are written inside the repository.
set -euo pipefail
cd "$(dirname "$0")/.."
RUNS=${RUNS:-7}
SIZES=${SIZES:-"100 1000 10000 100000 200000"}
TIME=/usr/bin/time
[ -x "$TIME" ] || { echo "GNU time is needed for peak memory: sudo apt install time" >&2; exit 1; }
OUT=$(mktemp -d /tmp/bytetable-bench.XXXXXX)

make -s core > /dev/null
make -s BUILD=build-bench EXTRA_CFLAGS=-O2 core > /dev/null

SALES_SCHEMA="order_id:int32,customer_id:int32,product_code:int32,quantity:int32,unit_price_piastres:int32,total_piastres:int32,city:string,channel:string"
READINGS_SCHEMA="sensor:int32,hour:int32,minute:int32,value:int32,flag:int32,unit:string"

gen_sales() { # rows -> stdout (same generator as demo/make_demo.sh)
    awk -v n="$1" 'BEGIN {
        split("Cairo Giza Alexandria Mansoura Tanta Zagazig Ismailia Asyut Luxor Aswan", city, " ");
        split("online store phone", channel, " ");
        seed = 20261216;
        print "order_id,customer_id,product_code,quantity,unit_price_piastres,total_piastres,city,channel";
        for (i = 1; i <= n; i++) {
            seed = (seed * 16807) % 2147483647; cust  = 500000 + seed % 400000;
            seed = (seed * 16807) % 2147483647; prod  = 1000 + seed % 9000;
            seed = (seed * 16807) % 2147483647; qty   = 1 + seed % 20;
            seed = (seed * 16807) % 2147483647; price = 1500 + seed % 248500;
            seed = (seed * 16807) % 2147483647; c = 1 + seed % 10;
            seed = (seed * 16807) % 2147483647; ch = 1 + seed % 3;
            printf "%d,%d,%d,%d,%d,%d,%s,%s\n", 100000000 + i, cust, prod, qty, price, qty * price, city[c], channel[ch];
        }
    }'
}

gen_readings() { # rows -> stdout: small numbers, 1-letter strings
    awk -v n="$1" 'BEGIN {
        split("C F K", unit, " ");
        seed = 1216;
        print "sensor,hour,minute,value,flag,unit";
        for (i = 1; i <= n; i++) {
            seed = (seed * 16807) % 2147483647; s = 1 + seed % 9;
            seed = (seed * 16807) % 2147483647; v = seed % 100;
            seed = (seed * 16807) % 2147483647; u = 1 + seed % 3;
            printf "%d,%d,%d,%d,%d,%s\n", s, int(i / 60) % 24, i % 60, v, seed % 2, unit[u];
        }
    }'
}

median() { sort -n | awk '{ v[NR] = $1 } END { print v[int((NR + 1) / 2)] }'; }
minimum() { sort -n | head -1; }

# measure BUILD PROFILE ROWS NAME command... : append RUNS timings (microseconds) to raw.tsv
measure() {
    local build=$1 profile=$2 rows=$3 name=$4
    shift 4
    "$@" > /dev/null 2>&1 || { echo "command failed: $*" >&2; exit 1; } # warm-up + sanity
    for ((k = 1; k <= RUNS; k++)); do
        local t0 t1
        t0=$(date +%s%N)
        "$@" > /dev/null 2>&1
        t1=$(date +%s%N)
        printf '%s\t%s\t%s\t%s\ttime_us\t%d\n' "$build" "$profile" "$rows" "$name" $(((t1 - t0) / 1000)) >> "$OUT/raw.tsv"
    done
    for ((k = 1; k <= 3; k++)); do
        "$TIME" -f %M -o "$OUT/rss.txt" "$@" > /dev/null 2>&1
        printf '%s\t%s\t%s\t%s\trss_kb\t%s\n' "$build" "$profile" "$rows" "$name" "$(tail -1 "$OUT/rss.txt")" >> "$OUT/raw.tsv"
    done
}

pick() { # build profile rows name kind -> values (one per line)
    awk -F'\t' -v b="$1" -v p="$2" -v r="$3" -v n="$4" -v k="$5" \
        '$1 == b && $2 == p && $3 == r && $4 == n && $5 == k { print $6 }' "$OUT/raw.tsv"
}

ms() { awk -v us="$1" 'BEGIN { printf "%.1f", us / 1000 }'; }

: > "$OUT/raw.tsv"
: > "$OUT/sizes.tsv"
for build in build build-bench; do
    CLI=./$build/bytetable
    measure "$build" - 0 startup "$CLI" --version
    for profile in sales readings; do
        for rows in $SIZES; do
            csv=$OUT/$profile-$rows.csv
            btbl=$OUT/$profile-$rows.btbl
            [ -f "$csv" ] || "gen_$profile" "$rows" > "$csv"
            schema=$SALES_SCHEMA
            [ "$profile" = readings ] && schema=$READINGS_SCHEMA
            measure "$build" "$profile" "$rows" validate "$CLI" validate "$csv" --schema "$schema"
            measure "$build" "$profile" "$rows" convert "$CLI" convert "$csv" "$btbl" --schema "$schema"
            measure "$build" "$profile" "$rows" info "$CLI" info "$btbl"
            measure "$build" "$profile" "$rows" read "$CLI" read "$btbl"
            if [ "$build" = build ]; then
                # the decoded file must give back exactly the original CSV text
                cmp -s "$csv" <("$CLI" read "$btbl") || { echo "round trip differs: $csv" >&2; exit 1; }
                cols=$(head -1 "$csv" | awk -F, '{ print NF }')
                printf '%s\t%s\t%s\t%s\t%s\n' "$profile" "$rows" "$cols" "$(stat -c %s "$csv")" "$(stat -c %s "$btbl")" >> "$OUT/sizes.tsv"
            fi
        done
    done
done

{
    echo "## Environment"
    echo
    echo "- Date: $(date -u +%Y-%m-%d), runs per measurement: $RUNS (median and minimum of wall time), peak memory: median of 3"
    echo "- CPU: $(lscpu | sed -n 's/^Model name: *//p' | head -1), $(nproc) logical CPUs"
    echo "- Kernel: $(uname -sr)"
    echo "- Compiler: $(gcc --version | head -1)"
    echo
    echo "## File sizes (every round trip byte-identical)"
    echo
    echo "| Profile | Rows | Columns | CSV bytes | BTBL bytes | BTBL / CSV |"
    echo "|---|---:|---:|---:|---:|---:|"
    while IFS=$'\t' read -r profile rows cols csvb btblb; do
        awk -v p="$profile" -v r="$rows" -v c="$cols" -v a="$csvb" -v b="$btblb" \
            'BEGIN { printf "| %s | %d | %d | %d | %d | %.1f%% |\n", p, r, c, a, b, 100 * b / a }'
    done < "$OUT/sizes.tsv"
    for build in build build-bench; do
        flags="-O0 -g (default make)"
        [ "$build" = build-bench ] && flags="-O2 -g"
        echo
        echo "## Wall time in ms, median (min) of $RUNS runs: $build/ ($flags)"
        echo
        s=$(pick "$build" - 0 startup time_us)
        echo "Process start-up (bytetable --version): $(ms "$(echo "$s" | median)") ms"
        echo
        echo "| Profile | Rows | validate (CSV -> table) | convert (CSV -> .btbl) | info (.btbl -> table) | read (.btbl -> CSV text) | rows/s convert | rows/s info |"
        echo "|---|---:|---:|---:|---:|---:|---:|---:|"
        for profile in sales readings; do
            for rows in $SIZES; do
                line="| $profile | $rows"
                for name in validate convert info read; do
                    v=$(pick "$build" "$profile" "$rows" "$name" time_us)
                    line="$line | $(ms "$(echo "$v" | median)") ($(ms "$(echo "$v" | minimum)"))"
                done
                for name in convert info; do
                    med=$(pick "$build" "$profile" "$rows" "$name" time_us | median)
                    line="$line | $(awk -v r="$rows" -v us="$med" 'BEGIN { printf "%.0f", r / (us / 1e6) }')"
                done
                echo "$line |"
            done
        done
        echo
        echo "## Peak memory (max RSS, MiB): $build/ ($flags)"
        echo
        echo "| Profile | Rows | validate | convert | info | read |"
        echo "|---|---:|---:|---:|---:|---:|"
        for profile in sales readings; do
            for rows in $SIZES; do
                line="| $profile | $rows"
                for name in validate convert info read; do
                    kb=$(pick "$build" "$profile" "$rows" "$name" rss_kb | median)
                    line="$line | $(awk -v kb="$kb" 'BEGIN { printf "%.1f", kb / 1024 }')"
                done
                echo "$line |"
            done
        done
    done
} | tee "$OUT/report.md"

rm -f "$OUT"/*.csv "$OUT"/*.btbl "$OUT/rss.txt"
echo
echo "raw numbers: $OUT/raw.tsv   report: $OUT/report.md"
