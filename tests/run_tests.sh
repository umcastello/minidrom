#!/bin/sh
set -u

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
BIN="$ROOT/minidrom"
CASES="$ROOT/tests/cases"
EXPECTED="$ROOT/tests/expected"
FAIL_CASES="$ROOT/tests/fail"
FAIL_EXPECTED="$ROOT/tests/fail_expected"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM

pass=0
fail=0

ok() {
    pass=$((pass + 1))
    printf 'ok %s\n' "$1"
}

not_ok() {
    name=$1
    shift
    fail=$((fail + 1))
    printf 'FAIL %s\n' "$name"
    for line in "$@"; do
        printf '  %s\n' "$line"
    done
}

show_diff() {
    label=$1
    expected=$2
    actual=$3
    if ! diff -u "$expected" "$actual" > "$TMP/diff.out" 2>&1; then
        printf '  %s difere:\n' "$label"
        sed 's/^/    /' "$TMP/diff.out"
        return 1
    fi
    return 0
}

if [ ! -x "$BIN" ]; then
    printf 'FAIL binário não encontrado: %s\n' "$BIN"
    printf '  Rode make antes de make test.\n'
    exit 1
fi

for file in "$CASES"/*.dr; do
    [ -e "$file" ] || continue
    base=$(basename "$file" .dr)
    out="$TMP/$base.out"
    err="$TMP/$base.err"
    exp="$EXPECTED/$base.out"
    exp_err="$EXPECTED/$base.err"

    "$BIN" "$file" > "$out" 2> "$err"
    status=$?
    if [ "$status" -ne 0 ]; then
        not_ok "$base" "status inesperado: $status" "$(cat "$err")"
        continue
    fi

    if [ ! -f "$exp" ]; then
        not_ok "$base" "saída esperada não encontrada: $exp"
        continue
    fi

    failed=0
    show_diff "stdout" "$exp" "$out" || failed=1
    if [ -f "$exp_err" ]; then
        show_diff "stderr" "$exp_err" "$err" || failed=1
    elif [ -s "$err" ]; then
        printf '  stderr inesperado:\n'
        sed 's/^/    /' "$err"
        failed=1
    fi

    if [ "$failed" -ne 0 ]; then
        fail=$((fail + 1))
        printf 'FAIL %s\n' "$base"
        continue
    fi

    if ! "$BIN" -c "$file" > "$TMP/check.out" 2> "$TMP/check.err"; then
        not_ok "$base (sintaxe)" "$(cat "$TMP/check.err")"
        continue
    fi

    ok "$base"
done

for file in "$FAIL_CASES"/*.dr; do
    [ -e "$file" ] || continue
    base=$(basename "$file" .dr)
    out="$TMP/fail-$base.out"
    err="$TMP/fail-$base.err"
    exp_out="$FAIL_EXPECTED/$base.out"
    exp_err="$FAIL_EXPECTED/$base.err"

    "$BIN" "$file" > "$out" 2> "$err"
    status=$?
    if [ "$status" -eq 0 ]; then
        not_ok "$base (esperava erro)" "programa terminou com status 0"
        continue
    fi

    if [ ! -f "$exp_err" ]; then
        not_ok "$base (esperava erro)" "stderr esperado não encontrado: $exp_err"
        continue
    fi

    failed=0
    show_diff "stderr" "$exp_err" "$err" || failed=1
    if [ -f "$exp_out" ]; then
        show_diff "stdout" "$exp_out" "$out" || failed=1
    elif [ -s "$out" ]; then
        printf '  stdout inesperado:\n'
        sed 's/^/    /' "$out"
        failed=1
    fi

    if [ "$failed" -ne 0 ]; then
        fail=$((fail + 1))
        printf 'FAIL %s (esperava erro)\n' "$base"
        continue
    fi

    ok "$base (erro esperado)"
done

# CLI: stdin, -e simples e múltiplos -e.
printf 'say("stdin");\n' | "$BIN" > "$TMP/cli-stdin.out" 2> "$TMP/cli-stdin.err"
status=$?
printf 'stdin\n' > "$TMP/cli-stdin.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-stdin.expected" "$TMP/cli-stdin.out" >/dev/null && [ ! -s "$TMP/cli-stdin.err" ]; then
    ok "cli stdin"
else
    not_ok "cli stdin" "status=$status" "$(cat "$TMP/cli-stdin.err")"
fi

"$BIN" -e 'say(1 + 2);' > "$TMP/cli-e.out" 2> "$TMP/cli-e.err"
status=$?
printf '3\n' > "$TMP/cli-e.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-e.expected" "$TMP/cli-e.out" >/dev/null && [ ! -s "$TMP/cli-e.err" ]; then
    ok "cli -e"
else
    not_ok "cli -e" "status=$status" "$(cat "$TMP/cli-e.err")"
fi

"$BIN" -e 'say("a");' -e 'say("b");' > "$TMP/cli-e2.out" 2> "$TMP/cli-e2.err"
status=$?
printf 'a\nb\n' > "$TMP/cli-e2.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-e2.expected" "$TMP/cli-e2.out" >/dev/null && [ ! -s "$TMP/cli-e2.err" ]; then
    ok "cli -e múltiplo"
else
    not_ok "cli -e múltiplo" "status=$status" "$(cat "$TMP/cli-e2.err")"
fi

"$BIN" -e 'say($ARGV[0]); say($ARGV[1]);' um dois > "$TMP/cli-argv.out" 2> "$TMP/cli-argv.err"
status=$?
printf 'um\ndois\n' > "$TMP/cli-argv.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-argv.expected" "$TMP/cli-argv.out" >/dev/null && [ ! -s "$TMP/cli-argv.err" ]; then
    ok "cli @ARGV"
else
    not_ok "cli @ARGV" "status=$status" "$(cat "$TMP/cli-argv.err")"
fi

"$BIN" -e 'say("antes"); exit(3); say("depois");' > "$TMP/cli-exit.out" 2> "$TMP/cli-exit.err"
status=$?
printf 'antes\n' > "$TMP/cli-exit.expected"
if [ "$status" -eq 3 ] && diff -q "$TMP/cli-exit.expected" "$TMP/cli-exit.out" >/dev/null && [ ! -s "$TMP/cli-exit.err" ]; then
    ok "cli exit"
else
    not_ok "cli exit" "status=$status" "$(cat "$TMP/cli-exit.err")"
fi

printf 'ana\nbia\n' | "$BIN" -e 'while (<>) { chomp; say($_); }' > "$TMP/cli-readline-stdin.out" 2> "$TMP/cli-readline-stdin.err"
status=$?
printf 'ana\nbia\n' > "$TMP/cli-readline-stdin.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-readline-stdin.expected" "$TMP/cli-readline-stdin.out" >/dev/null && [ ! -s "$TMP/cli-readline-stdin.err" ]; then
    ok "cli readline stdin"
else
    not_ok "cli readline stdin" "status=$status" "$(cat "$TMP/cli-readline-stdin.err")"
fi

printf 'um\ndois\n' > "$TMP/input1.txt"
printf 'tres\n' > "$TMP/input2.txt"
"$BIN" -e 'while (<>) { chomp; say($_); }' "$TMP/input1.txt" "$TMP/input2.txt" > "$TMP/cli-readline-files.out" 2> "$TMP/cli-readline-files.err"
status=$?
printf 'um\ndois\ntres\n' > "$TMP/cli-readline-files.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-readline-files.expected" "$TMP/cli-readline-files.out" >/dev/null && [ ! -s "$TMP/cli-readline-files.err" ]; then
    ok "cli readline arquivos"
else
    not_ok "cli readline arquivos" "status=$status" "$(cat "$TMP/cli-readline-files.err")"
fi

printf 'ana\nbia\n' | "$BIN" -n -e 'chomp; say($_);' > "$TMP/cli-n.out" 2> "$TMP/cli-n.err"
status=$?
printf 'ana\nbia\n' > "$TMP/cli-n.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-n.expected" "$TMP/cli-n.out" >/dev/null && [ ! -s "$TMP/cli-n.err" ]; then
    ok "cli -n stdin"
else
    not_ok "cli -n stdin" "status=$status" "$(cat "$TMP/cli-n.err")"
fi

printf 'ana\nbia\n' | "$BIN" -p -e '$_ = uc($_);' > "$TMP/cli-p.out" 2> "$TMP/cli-p.err"
status=$?
printf 'ANA\nBIA\n' > "$TMP/cli-p.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-p.expected" "$TMP/cli-p.out" >/dev/null && [ ! -s "$TMP/cli-p.err" ]; then
    ok "cli -p stdin"
else
    not_ok "cli -p stdin" "status=$status" "$(cat "$TMP/cli-p.err")"
fi

printf 'a\nb\nc\n' | "$BIN" -n -e 'chomp; if ($_ eq "b") { next; } say($_);' > "$TMP/cli-n-next.out" 2> "$TMP/cli-n-next.err"
status=$?
printf 'a\nc\n' > "$TMP/cli-n-next.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-n-next.expected" "$TMP/cli-n-next.out" >/dev/null && [ ! -s "$TMP/cli-n-next.err" ]; then
    ok "cli -n next"
else
    not_ok "cli -n next" "status=$status" "$(cat "$TMP/cli-n-next.err")"
fi

"$BIN" -j2 -n -e 'chomp; say($_);' "$TMP/input1.txt" "$TMP/input2.txt" > "$TMP/cli-j-files.out" 2> "$TMP/cli-j-files.err"
status=$?
printf 'um\ndois\ntres\n' > "$TMP/cli-j-files.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-files.expected" "$TMP/cli-j-files.out" >/dev/null && [ ! -s "$TMP/cli-j-files.err" ]; then
    ok "cli -j arquivos"
else
    not_ok "cli -j arquivos" "status=$status" "$(cat "$TMP/cli-j-files.err")"
fi

seq 1 50 > "$TMP/input-many.txt"
"$BIN" -j4 -n -e 'chomp; say($_);' "$TMP/input-many.txt" > "$TMP/cli-j-single.out" 2> "$TMP/cli-j-single.err"
status=$?
seq 1 50 > "$TMP/cli-j-single.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-single.expected" "$TMP/cli-j-single.out" >/dev/null && [ ! -s "$TMP/cli-j-single.err" ]; then
    ok "cli -j um arquivo"
else
    not_ok "cli -j um arquivo" "status=$status" "$(cat "$TMP/cli-j-single.err")"
fi

"$BIN" -j2 -n -e 'state $n = 0; $n++; say($n);' "$TMP/input1.txt" "$TMP/input2.txt" > "$TMP/cli-j-state.out" 2> "$TMP/cli-j-state.err"
status=$?
printf '1\n2\n3\n' > "$TMP/cli-j-state.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-state.expected" "$TMP/cli-j-state.out" >/dev/null && [ ! -s "$TMP/cli-j-state.err" ]; then
    ok "cli -j state sequencial"
else
    not_ok "cli -j state sequencial" "status=$status" "$(cat "$TMP/cli-j-state.err")"
fi

"$BIN" -j65 -n -e 'say($_);' "$TMP/input1.txt" > "$TMP/cli-j-invalido.out" 2> "$TMP/cli-j-invalido.err"
status=$?
if [ "$status" -ne 0 ]; then
    ok "cli -j invalido"
else
    not_ok "cli -j invalido" "esperava status diferente de zero"
fi

printf 'a\na\na\na\n' > "$TMP/input-cap.txt"
"$BIN" -j2 -n -e 'say($1 // "none"); $_ =~ /(a)/;' "$TMP/input-cap.txt" > "$TMP/cli-j-cap.out" 2> "$TMP/cli-j-cap.err"
status=$?
printf 'none\na\na\na\n' > "$TMP/cli-j-cap.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-cap.expected" "$TMP/cli-j-cap.out" >/dev/null && [ ! -s "$TMP/cli-j-cap.err" ]; then
    ok "cli -j capturas sequencial"
else
    not_ok "cli -j capturas sequencial" "status=$status" "$(cat "$TMP/cli-j-cap.err")"
fi

if "$ROOT/tests/run_differential.sh" > "$TMP/differential.out" 2>&1; then
    cat "$TMP/differential.out"
    ok "diferenciais vs Perl"
else
    cat "$TMP/differential.out"
    not_ok "diferenciais vs Perl"
fi

cat > "$TMP/script-shebang.dr" <<'EOF'
#!/usr/bin/env minidrom
say("shebang");
EOF
chmod +x "$TMP/script-shebang.dr"
PATH="$ROOT:$PATH" "$TMP/script-shebang.dr" > "$TMP/cli-shebang.out" 2> "$TMP/cli-shebang.err"
status=$?
printf 'shebang\n' > "$TMP/cli-shebang.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-shebang.expected" "$TMP/cli-shebang.out" >/dev/null && [ ! -s "$TMP/cli-shebang.err" ]; then
    ok "cli shebang executável"
else
    not_ok "cli shebang executável" "status=$status" "$(cat "$TMP/cli-shebang.err")"
fi

if "$ROOT/tests/run_recipes.sh" > "$TMP/recipes.out" 2>&1; then
    cat "$TMP/recipes.out"
    ok "receitas comparativas"
else
    cat "$TMP/recipes.out"
    not_ok "receitas comparativas"
fi

"$BIN" -j2 -n -e '$_ =~ /(a)/; say("$1");' "$TMP/input-cap.txt" > "$TMP/cli-j-cap-interp.out" 2> "$TMP/cli-j-cap-interp.err"
status=$?
printf 'a\na\na\na\n' > "$TMP/cli-j-cap-interp.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-cap-interp.expected" "$TMP/cli-j-cap-interp.out" >/dev/null && [ ! -s "$TMP/cli-j-cap-interp.err" ]; then
    ok "cli -j captura interpolada sequencial"
else
    not_ok "cli -j captura interpolada sequencial" "status=$status" "$(cat "$TMP/cli-j-cap-interp.err")"
fi

seq 1 4 > "$TMP/input-num.txt"
"$BIN" -j2 -n -e 'sub contador { state $n = 0; $n++; return $n; } say(contador());' "$TMP/input-num.txt" > "$TMP/cli-j-state-sub.out" 2> "$TMP/cli-j-state-sub.err"
status=$?
printf '1\n2\n3\n4\n' > "$TMP/cli-j-state-sub.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-state-sub.expected" "$TMP/cli-j-state-sub.out" >/dev/null && [ ! -s "$TMP/cli-j-state-sub.err" ]; then
    ok "cli -j sub com state sequencial"
else
    not_ok "cli -j sub com state sequencial" "status=$status" "$(cat "$TMP/cli-j-state-sub.err")"
fi

"$BIN" -j2 -n -e 'say(1 / 0);' "$TMP/input-num.txt" > "$TMP/cli-j-erro.out" 2> "$TMP/cli-j-erro.err"
status=$?
if [ "$status" -ne 0 ]; then
    ok "cli -j erro propaga status"
else
    not_ok "cli -j erro propaga status" "esperava status diferente de zero"
fi

"$BIN" -j2 -n -e 'my @v = sort ("x", $1 // "none"); say(join(",", @v)); $_ =~ /(a)/;' "$TMP/input-cap.txt" > "$TMP/cli-j-sort-cap.out" 2> "$TMP/cli-j-sort-cap.err"
status=$?
printf 'none,x\na,x\na,x\na,x\n' > "$TMP/cli-j-sort-cap.expected"
if [ "$status" -eq 0 ] && diff -q "$TMP/cli-j-sort-cap.expected" "$TMP/cli-j-sort-cap.out" >/dev/null && [ ! -s "$TMP/cli-j-sort-cap.err" ]; then
    ok "cli -j sort captura sequencial"
else
    not_ok "cli -j sort captura sequencial" "status=$status" "$(cat "$TMP/cli-j-sort-cap.err")"
fi

printf '\n%d passaram, %d falharam\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
