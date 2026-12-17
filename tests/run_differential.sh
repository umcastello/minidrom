#!/bin/sh
# Testes diferenciais: compara stdout/status do minidrom com o Perl 5
# nos comportamentos que o minidrom promete preservar.
# Divergências deliberadas ficam listadas em README.md deste diretório
# e propositalmente fora desta suíte.
set -u

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
BIN="$ROOT/minidrom"
CASES="$ROOT/tests/differential"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM

if ! command -v perl >/dev/null 2>&1; then
    echo "perl não encontrado; testes diferenciais pulados"
    exit 0
fi

pass=0
fail=0
for file in "$CASES"/*.dr; do
    [ -e "$file" ] || continue
    base=$(basename "$file" .dr)

    "$BIN" "$file" > "$TMP/mini.out" 2> "$TMP/mini.err"
    mini_status=$?
    perl -Mfeature=say "$file" > "$TMP/perl.out" 2> "$TMP/perl.err"
    perl_status=$?

    if [ "$mini_status" -ne "$perl_status" ]; then
        fail=$((fail + 1))
        printf 'FAIL diferencial %s (status minidrom=%s perl=%s)\n' "$base" "$mini_status" "$perl_status"
        continue
    fi

    if ! diff -u "$TMP/perl.out" "$TMP/mini.out" > "$TMP/diff.out" 2>&1; then
        fail=$((fail + 1))
        printf 'FAIL diferencial %s\n' "$base"
        sed 's/^/  /' "$TMP/diff.out"
        continue
    fi

    pass=$((pass + 1))
    printf 'ok diferencial %s\n' "$base"
done

printf 'diferenciais: %d passaram, %d falharam\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
