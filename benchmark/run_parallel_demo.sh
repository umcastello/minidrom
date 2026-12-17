#!/bin/sh
# Demo comparativa do paralelismo -j do minidrom.
# Uso: ./benchmark/run_parallel_demo.sh
# Mostra equivalência -j1 vs -j4 (ordem preservada) e compara com awk.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
BIN="$ROOT/minidrom"
DATA_DIR="$ROOT/benchmark/data"
DATA="$DATA_DIR/app.log"
RESULTS="$ROOT/benchmark/parallel_demo_results.md"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM

if [ ! -x "$BIN" ]; then
    echo "minidrom não encontrado em $BIN; rode make antes." >&2
    exit 1
fi
for tool in awk hyperfine sha256sum; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "ferramenta necessária não encontrada: $tool" >&2
        exit 1
    }
done

mkdir -p "$DATA_DIR"
if [ ! -s "$DATA" ] || [ "$(wc -l < "$DATA")" != "500000" ]; then
    awk '
        BEGIN {
            srand(42)
            for (i = 0; i < 500000; i++) {
                level = (i % 20 == 0) ? "ERROR" : (i % 20 == 1 ? "WARN" : "INFO")
                service = (i % 3 == 0) ? "api" : (i % 3 == 1 ? "web" : "worker")
                op = (i % 4 == 0) ? "GET" : (i % 4 == 1 ? "POST" : (i % 4 == 2 ? "PUT" : "DELETE"))
                printf "2026-01-01T00:%02d:%02d %s %s %s %d user%d\n", int(i / 60) % 60, i % 60, level, service, op, (i * 37) % 1000, i % 1000
            }
        }' > "$DATA.tmp"
    mv "$DATA.tmp" "$DATA"
fi

awk 'NR <= 200' "$DATA" > "$TMP/small.log"

CODE='print($_) if ($_ =~ /ERROR/);'

"$BIN" -j1 -n -e "$CODE" "$DATA" > "$TMP/filter-j1.out"
"$BIN" -j4 -n -e "$CODE" "$DATA" > "$TMP/filter-j4.out"
awk '/ERROR/' "$DATA" > "$TMP/filter-awk.out"

if ! cmp -s "$TMP/filter-j1.out" "$TMP/filter-j4.out"; then
    echo "demo: saídas -j1 e -j4 divergem" >&2
    exit 1
fi
if ! cmp -s "$TMP/filter-j1.out" "$TMP/filter-awk.out"; then
    echo "demo: saída do minidrom diverge do awk" >&2
    exit 1
fi

hash_j1=$(sha256sum "$TMP/filter-j1.out" | awk '{print $1}')
hash_j4=$(sha256sum "$TMP/filter-j4.out" | awk '{print $1}')
hash_awk=$(sha256sum "$TMP/filter-awk.out" | awk '{print $1}')

{
    echo "# Demo comparativa de paralelismo (-j)"
    echo
    echo "Gerada por \`benchmark/run_parallel_demo.sh\` em $(date -u '+%Y-%m-%d %H:%M UTC')."
    echo
    echo "- Ambiente: $(uname -srm)"
    if command -v lscpu >/dev/null 2>&1; then
        lscpu | grep -E 'Model name|CPU\(s\):|Thread\(s\) per core|Core\(s\) per socket' | head -n 4 | sed 's/^/- CPU: /' || true
    fi
    echo "- minidrom: $("$BIN" --version)"
    echo "- Dataset: $DATA ($(wc -l < "$DATA") linhas, $(wc -c < "$DATA") bytes)"
    echo
    echo "## Equivalência e ordem"
    echo
    echo "Comando (troque \`4\` por \`1\` para o sequencial):"
    echo
    echo '```sh'
    echo "$BIN -j4 -n -e 'print(\$_) if (\$_ =~ /ERROR/);' benchmark/data/app.log"
    echo '```'
    echo
    echo "- SHA-256 saída -j1: \`$hash_j1\`"
    echo "- SHA-256 saída -j4: \`$hash_j4\`"
    echo "- SHA-256 saída awk: \`$hash_awk\`"
    echo "- Resultado: \`cmp\` não encontrou diferenças (ordem preservada)."
    echo
    echo "## Tempo no arquivo grande"
    echo
} > "$RESULTS.tmp"

hyperfine --warmup 1 --runs 3 --export-markdown "$TMP/big.md" \
    --command-name 'minidrom -j1' "$BIN -j1 -n -e '$CODE' $DATA >/dev/null" \
    --command-name 'minidrom -j4' "$BIN -j4 -n -e '$CODE' $DATA >/dev/null" \
    --command-name awk "awk '/ERROR/' $DATA >/dev/null" \
    >> "$RESULTS.tmp" 2>/dev/null
cat "$TMP/big.md" >> "$RESULTS.tmp"
echo >> "$RESULTS.tmp"

{
    echo "## Overhead em arquivo pequeno (200 linhas)"
    echo
    echo "Em arquivos pequenos, ou vindo da stdin, o paralelismo tende a não compensar: há custo de fork/temporários e, sem arquivos em \`@ARGV\`, o minidrom recua para sequencial."
    echo
} >> "$RESULTS.tmp"

hyperfine --warmup 1 --runs 5 --export-markdown "$TMP/small.md" \
    --command-name 'minidrom -j1' "$BIN -j1 -n -e '$CODE' $TMP/small.log >/dev/null" \
    --command-name 'minidrom -j4' "$BIN -j4 -n -e '$CODE' $TMP/small.log >/dev/null" \
    --command-name awk "awk '/ERROR/' $TMP/small.log >/dev/null" \
    >> "$RESULTS.tmp" 2>/dev/null
cat "$TMP/small.md" >> "$RESULTS.tmp"
echo >> "$RESULTS.tmp"

mv "$RESULTS.tmp" "$RESULTS"
echo "Demo salva em $RESULTS"
echo "SHA-256 -j1: $hash_j1"
echo "SHA-256 -j4: $hash_j4"
echo "SHA-256 awk: $hash_awk"
