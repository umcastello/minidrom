#!/bin/sh
# Receitas comparativas: mesmo problema em sed/awk/minidrom deve dar a mesma saída.
set -u

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
BIN="$ROOT/minidrom"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM

fail=0
check() {
    name=$1
    shift
    first=$1
    shift
    expected=$(eval "$first")
    for cmd in "$@"; do
        got=$(eval "$cmd")
        if [ "$got" != "$expected" ]; then
            echo "FAIL receita $name" >&2
            echo "esperado:" >&2
            printf '%s\n' "$expected" >&2
            echo "obtido:" >&2
            printf '%s\n' "$got" >&2
            fail=1
            return
        fi
    done
    echo "ok receita $name"
}

cat > "$TMP/app.log" <<'EOF'
2026-01-01T00:00:00 ERROR api GET 10 user0
2026-01-01T00:00:20 INFO web POST 20 user1
2026-01-01T00:00:40 ERROR worker PUT 30 user2
2026-01-01T00:01:00 WARN api DELETE 40 user3
EOF

check "filtrar ERROR" \
    "$BIN -n -e 'print(\$_) if (\$_ =~ /ERROR/);' $TMP/app.log" \
    "awk '/ERROR/' $TMP/app.log" \
    "sed -n '/ERROR/p' $TMP/app.log"

check "extrair terceiro campo" \
    "$BIN -e 'while (<>) { chomp; my @f = split /\\s+/, \$_; say(\$f[2]); }' $TMP/app.log" \
    "awk '{ print \$3 }' $TMP/app.log" \
    "sed -E 's/^[^ ]+ [^ ]+ ([^ ]+).*/\\1/' $TMP/app.log"

check "somar quinta coluna" \
    "$BIN -e 'my \$s = 0; while (<>) { chomp; my @f = split /\\s+/, \$_; \$s = \$s + \$f[4]; } say(\$s);' $TMP/app.log" \
    "awk '{ s += \$5 } END { print s }' $TMP/app.log"

exit "$fail"
