#!/usr/bin/env bash
# End-to-end tests of the real CLI on real files.
# Usage: tests/integration.sh path/to/bytetable
# Prints PASS/FAIL per test and exits 1 if any test failed.

BIN="${1:-./build/bytetable}"
FIX="tests/fixtures"
WORK="$(mktemp -d /tmp/bytetable_it_XXXXXX)"
trap 'rm -rf "$WORK"' EXIT

pass=0
failed=0
ok()   { echo "PASS  $1"; pass=$((pass + 1)); }
bad()  { echo "FAIL  $1"; failed=$((failed + 1)); }
# expect_exit <name> <expected-code> <command...>
expect_exit() {
    local name="$1" want="$2"; shift 2
    "$@" >"$WORK/out.txt" 2>"$WORK/err.txt"
    local got=$?
    if [ "$got" -eq "$want" ]; then ok "$name (exit $got)"; else bad "$name (exit $got, expected $want)"; cat "$WORK/err.txt"; fi
}

# IT-01 convert valid CSV (LF) with explicit schema
SCHEMA="id:int32,name:string,city:string,grade:int32"
expect_exit "IT-01 convert students.csv" 0 "$BIN" convert "$FIX/students.csv" "$WORK/s.btbl" --schema "$SCHEMA"

# IT-02 round trip: read prints canonical CSV identical to the original file
"$BIN" read "$WORK/s.btbl" >"$WORK/back.csv" 2>/dev/null
if cmp -s "$WORK/back.csv" "$FIX/students.csv"; then ok "IT-02 round trip students.csv byte-identical"; else bad "IT-02 round trip"; diff "$WORK/back.csv" "$FIX/students.csv"; fi

# IT-03 CRLF + no final newline gives the same table
expect_exit "IT-03 convert students_crlf.csv" 0 "$BIN" convert "$FIX/students_crlf.csv" "$WORK/c.btbl" --schema "$SCHEMA"
if cmp -s "$WORK/s.btbl" "$WORK/c.btbl"; then ok "IT-03 CRLF file gives identical .btbl"; else bad "IT-03 CRLF .btbl differs"; fi

# IT-04 known bytes: CLI output equals the documented 58-byte example
"$BIN" convert "$FIX/known.csv" "$WORK/k.btbl" --schema "id:int32,name:string,grade:int32" >/dev/null 2>&1
want="4254424c010003000200000001026964""02046e616d650105677261646565000000050041686d65645a000000""6600000004004d6f6e615500""0000"
got="$(od -An -tx1 -v "$WORK/k.btbl" | tr -d ' \n')"
if [ "$got" = "$want" ]; then ok "IT-04 known-byte file (58 bytes)"; else bad "IT-04 known bytes"; echo "got:  $got"; fi

# IT-05 info and suggest
"$BIN" info "$WORK/s.btbl" >"$WORK/info.txt" 2>&1
if grep -q "Rows:     4" "$WORK/info.txt" && grep -q "Columns:  4" "$WORK/info.txt"; then ok "IT-05 info rows/columns"; else bad "IT-05 info"; cat "$WORK/info.txt"; fi
if [ "$("$BIN" suggest "$FIX/students.csv")" = "$SCHEMA" ]; then ok "IT-06 suggest schema"; else bad "IT-06 suggest schema"; fi

# IT-07 validation errors: exit 1 and every bad line reported
expect_exit "IT-07 validate bad_types.csv" 1 "$BIN" validate "$FIX/bad_types.csv" --schema "id:int32,name:string,grade:int32"
n=$(grep -c "^  line" "$WORK/err.txt")
if [ "$n" -eq 4 ] && grep -q "line 3" "$WORK/err.txt" && grep -q "line 6" "$WORK/err.txt"; then ok "IT-07 four errors with line numbers"; else bad "IT-07 error report"; cat "$WORK/err.txt"; fi

# IT-08 malformed CSV
expect_exit "IT-08 unterminated quote" 1 "$BIN" validate "$FIX/bad_quote.csv"

# IT-09 missing input → I/O error; bad usage → 2
expect_exit "IT-09 missing input file" 3 "$BIN" read "$WORK/does_not_exist.btbl"
expect_exit "IT-10 usage error" 2 "$BIN" convert onlyone.csv
expect_exit "IT-10b unknown schema type" 1 "$BIN" validate "$FIX/known.csv" --schema "id:float,name:string,grade:int32"

# IT-11 (T-IO-03) failed conversion leaves the existing output untouched
cp "$WORK/s.btbl" "$WORK/keep.btbl"
before="$(cksum < "$WORK/keep.btbl")"
"$BIN" convert "$FIX/bad_types.csv" "$WORK/keep.btbl" >/dev/null 2>&1
after="$(cksum < "$WORK/keep.btbl")"
if [ "$before" = "$after" ] && [ ! -e "$WORK/keep.btbl.tmp" ]; then ok "IT-11 old output preserved on failed conversion"; else bad "IT-11 output changed"; fi

# IT-12 corrupted binary files are rejected (never crash)
head -c 20 "$WORK/s.btbl" > "$WORK/trunc.btbl"
expect_exit "IT-12 truncated .btbl" 1 "$BIN" read "$WORK/trunc.btbl"
cp "$WORK/s.btbl" "$WORK/magic.btbl"; printf 'XXXX' | dd of="$WORK/magic.btbl" bs=1 seek=0 conv=notrunc 2>/dev/null
expect_exit "IT-13 bad magic" 1 "$BIN" read "$WORK/magic.btbl"
cp "$WORK/s.btbl" "$WORK/ver.btbl"; printf '\002' | dd of="$WORK/ver.btbl" bs=1 seek=4 conv=notrunc 2>/dev/null
expect_exit "IT-14 unsupported version" 1 "$BIN" read "$WORK/ver.btbl"
cp "$WORK/s.btbl" "$WORK/extra.btbl"; printf 'Z' >> "$WORK/extra.btbl"
expect_exit "IT-15 trailing garbage" 1 "$BIN" read "$WORK/extra.btbl"
expect_exit "IT-16 CSV given to reader" 1 "$BIN" read "$FIX/students.csv"

# IT-17 large file: 100000 rows, convert + byte-identical round trip, sizes printed
awk 'BEGIN { print "id,name,score"; for (i = 1; i <= 100000; i++) printf "%d,user_%d,%d\n", i * 7919, i, (i * 37) % 100000 - 50000 }' > "$WORK/big.csv"
expect_exit "IT-17 convert 100000 rows" 0 "$BIN" convert "$WORK/big.csv" "$WORK/big.btbl" --schema "id:int32,name:string,score:int32"
grep -E "size" "$WORK/out.txt" | sed 's/^/      /'
"$BIN" read "$WORK/big.btbl" > "$WORK/big_back.csv" 2>/dev/null
if cmp -s "$WORK/big.csv" "$WORK/big_back.csv"; then ok "IT-17 100000-row round trip identical"; else bad "IT-17 round trip"; fi

# IT-18 hex dump of the known file
first="$("$BIN" hex "$WORK/k.btbl" | head -1)"
if [ "$first" = "00000000  42 54 42 4c 01 00 03 00  02 00 00 00 01 02 69 64  |BTBL..........id|" ]; then ok "IT-18 hex dump"; else bad "IT-18 hex dump"; echo "$first"; fi

# IT-19 converting a CSV onto itself is refused and the CSV stays unchanged
cp "$FIX/students.csv" "$WORK/self.csv"
before="$(cksum < "$WORK/self.csv")"
expect_exit "IT-19 convert onto its own input refused" 2 "$BIN" convert "$WORK/self.csv" "$WORK/./self.csv" --schema "$SCHEMA"
if [ "$before" = "$(cksum < "$WORK/self.csv")" ]; then ok "IT-19 input CSV unchanged"; else bad "IT-19 input CSV was overwritten"; fi

# IT-20 a mistyped option or a missing value is a usage error (exit 2), never ignored
expect_exit "IT-20 misspelled --schmea refused" 2 "$BIN" convert "$FIX/students.csv" "$WORK/typo.btbl" --schmea "$SCHEMA"
if [ ! -e "$WORK/typo.btbl" ]; then ok "IT-20 nothing written after a usage error"; else bad "IT-20 output written"; fi
expect_exit "IT-21 --schema without a value" 2 "$BIN" validate "$FIX/students.csv" --schema
expect_exit "IT-21b extra file argument" 2 "$BIN" info "$WORK/s.btbl" "$WORK/k.btbl"

# IT-22 a symlink at the temporary path is not followed: its target stays unchanged
printf 'keep me\n' > "$WORK/victim.txt"
ln -s "$WORK/victim.txt" "$WORK/link.btbl.tmp"
expect_exit "IT-22 existing link.btbl.tmp refused" 3 "$BIN" convert "$FIX/students.csv" "$WORK/link.btbl" --schema "$SCHEMA"
if [ "$(cat "$WORK/victim.txt")" = "keep me" ] && [ ! -e "$WORK/link.btbl" ]; then ok "IT-22 symlink target untouched"; else bad "IT-22 symlink target overwritten"; fi

# IT-23 the schema printed by suggest validates the same file (header "id, name")
printf 'id, name\n1, Ali\n' > "$WORK/spaced.csv"
expect_exit "IT-23 suggest output validates again" 0 "$BIN" validate "$WORK/spaced.csv" --schema "$("$BIN" suggest "$WORK/spaced.csv")"

# IT-24 a NUL byte inside a stored string is rejected, not printed cut short
printf 'BTBL\001\000\001\000\001\000\000\000\002\001s\003\000a\000b' > "$WORK/nul.btbl"
expect_exit "IT-24 NUL inside a string rejected" 1 "$BIN" read "$WORK/nul.btbl"

# IT-25 an input file that happens to be named like the output's temp file is never touched
cp "$FIX/students.csv" "$WORK/data.tmp"
before="$(cksum < "$WORK/data.tmp")"
expect_exit "IT-25 input named <output>.tmp refused" 3 "$BIN" convert "$WORK/data.tmp" "$WORK/data" --schema "$SCHEMA"
if [ "$before" = "$(cksum < "$WORK/data.tmp")" ]; then ok "IT-25 input unchanged"; else bad "IT-25 input changed"; fi

# IT-26 a failed write to stdout is an I/O error, not success
"$BIN" read "$WORK/s.btbl" > /dev/full 2>"$WORK/err.txt"; got=$?
if [ "$got" -eq 3 ]; then ok "IT-26 /dev/full gives exit 3"; else bad "IT-26 /dev/full gave exit $got"; fi

# IT-27 a FIFO given as input is refused at once (no hang)
mkfifo "$WORK/pipe.csv"
expect_exit "IT-27 FIFO input refused" 3 timeout 5 "$BIN" validate "$WORK/pipe.csv" --schema "id:int32"

# IT-28 one cell-limit rule: 2,000,000 data cells + header pass, one more fails
awk 'BEGIN { print "n"; for (i = 0; i < 2000000; i++) print i % 10 }' > "$WORK/cells.csv"
expect_exit "IT-28 2000000 data cells accepted" 0 "$BIN" validate "$WORK/cells.csv" --schema "n:int32"
echo 7 >> "$WORK/cells.csv"
expect_exit "IT-28b 2000001 data cells refused" 1 "$BIN" validate "$WORK/cells.csv" --schema "n:int32"

# IT-29 blank lines in a one-column CSV are reported, not silently dropped
printf 'n\n1\n\n2\n' > "$WORK/one.csv"
expect_exit "IT-29 one-column file with a blank line" 0 "$BIN" validate "$WORK/one.csv" --schema "n:int32"
if grep -q "1 blank line(s) skipped" "$WORK/err.txt"; then ok "IT-29 blank line reported"; else bad "IT-29 no note"; fi

# IT-30 a replaced output keeps its permissions
cp "$WORK/s.btbl" "$WORK/priv.btbl"; chmod 600 "$WORK/priv.btbl"
"$BIN" convert "$FIX/students.csv" "$WORK/priv.btbl" --schema "$SCHEMA" > /dev/null 2>&1
if [ "$(stat -c %a "$WORK/priv.btbl")" = "600" ]; then ok "IT-30 mode 600 kept"; else bad "IT-30 mode is $(stat -c %a "$WORK/priv.btbl")"; fi

# IT-31 the GUI tour script refuses to empty a folder it did not make
# (the refusal comes before the GUI build, so GTK is not needed here)
mkdir "$WORK/mine"; echo keep > "$WORK/mine/keep.txt"
expect_exit "IT-31 gui_tour.sh refuses a foreign folder" 2 bash tests/gui_tour.sh "$WORK/mine"
if [ -f "$WORK/mine/keep.txt" ]; then ok "IT-31 foreign file kept"; else bad "IT-31 foreign file deleted"; fi

echo
echo "integration: $pass passed, $failed failed"
[ "$failed" -eq 0 ]
