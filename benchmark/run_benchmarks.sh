#!/bin/sh
# Benchmarks reproduzíveis do minidrom contra Perl/awk/sed/grep.
# Uso: BENCH_LINES=500000 BENCH_RUNS=3 ./benchmark/run_benchmarks.sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
BIN="$ROOT/minidrom"
DATA_DIR="$ROOT/benchmark/data"
DATA="$DATA_DIR/app.log"
RESULTS="$ROOT/benchmark/results.md"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT INT TERM

LINES=${BENCH_LINES:-500000}
RUNS=${BENCH_RUNS:-3}

if [ ! -x "$BIN" ]; then
    echo "minidrom não encontrado em $BIN; rode make antes." >&2
    exit 1
fi
for tool in hyperfine awk sed grep perl; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "ferramenta necessária não encontrada: $tool" >&2
        exit 1
    }
done

mkdir -p "$DATA_DIR"
gerar_dados=0
if [ ! -s "$DATA" ]; then
    gerar_dados=1
elif [ "$(wc -l < "$DATA")" != "$LINES" ]; then
    gerar_dados=1
fi
if [ "$gerar_dados" -eq 1 ]; then
    awk -v n="$LINES" '
        BEGIN {
            srand(42)
            for (i = 0; i < n; i++) {
                level = (i % 20 == 0) ? "ERROR" : (i % 20 == 1 ? "WARN" : "INFO")
                service = (i % 3 == 0) ? "api" : (i % 3 == 1 ? "web" : "worker")
                op = (i % 4 == 0) ? "GET" : (i % 4 == 1 ? "POST" : (i % 4 == 2 ? "PUT" : "DELETE"))
                printf "2026-01-01T00:%02d:%02d %s %s %s %d user%d\n", int(i / 60) % 60, i % 60, level, service, op, (i * 37) % 1000, i % 1000
            }
        }' > "$DATA.tmp"
    mv "$DATA.tmp" "$DATA"
fi

count_mini="$BIN -e 'my \$n = 0; while (<>) { \$n++; } say(\$n);' $DATA"
count_perl="perl -e '\$n = 0; while (<>) { \$n++; } print \"\$n\\n\";' $DATA"
count_awk="awk 'END { print NR }' $DATA"
count_sed="sed -n '\$=' $DATA"
count_grep="grep -c . $DATA"

filter_mini="$BIN -e 'while (<>) { print(\$_) if (\$_ =~ /ERROR/); }' $DATA"
filter_perl="perl -ne 'print if /ERROR/' $DATA"
filter_awk="awk '/ERROR/' $DATA"
filter_sed="sed -n '/ERROR/p' $DATA"
filter_grep="grep ERROR $DATA"

field_mini="$BIN -e 'while (<>) { chomp; my @f = split /\\s+/, \$_; say(\$f[2]); }' $DATA"
field_perl="perl -ane 'print \"\$F[2]\\n\"' $DATA"
field_awk="awk '{ print \$3 }' $DATA"
field_sed="sed -E 's/^[^ ]+ [^ ]+ ([^ ]+).*/\\1/' $DATA"

sum_mini="$BIN -e 'my \$s = 0; while (<>) { chomp; my @f = split /\\s+/, \$_; \$s = \$s + \$f[4]; } say(\$s);' $DATA"
sum_perl="perl -ane '\$s += \$F[4]} END { print \"\$s\\n\"' $DATA"
sum_awk="awk '{ s += \$5 } END { print s }' $DATA"

check_equal() {
    name=$1
    shift
    first=$1
    shift
    expected=$(eval "$first")
    for cmd in "$@"; do
        got=$(eval "$cmd")
        if [ "$got" != "$expected" ]; then
            echo "checagem falhou em $name" >&2
            echo "esperado: $expected" >&2
            echo "obtido:   $got" >&2
            exit 1
        fi
    done
}

check_hash() {
    name=$1
    shift
    first=$1
    shift
    expected=$(eval "$first" | sha256sum | awk '{print $1}')
    for cmd in "$@"; do
        got=$(eval "$cmd" | sha256sum | awk '{print $1}')
        if [ "$got" != "$expected" ]; then
            echo "checagem falhou em $name" >&2
            exit 1
        fi
    done
}

check_equal "count" "$count_mini" "$count_perl" "$count_awk" "$count_sed" "$count_grep"
check_hash "filter" "$filter_mini" "$filter_perl" "$filter_awk" "$filter_sed" "$filter_grep"
check_hash "field" "$field_mini" "$field_perl" "$field_awk" "$field_sed"
check_equal "sum" "$sum_mini" "$sum_perl" "$sum_awk"

mini_rss=""
perl_rss=""
if [ -x /usr/bin/time ]; then
    mini_rss=$(/usr/bin/time -v "$BIN" -e 'say("oi");' 2>&1 >/dev/null | awk '/Maximum resident set size/ { print $NF }' || true)
    perl_rss=$(/usr/bin/time -v perl -Mfeature=say -e 'say "oi";' 2>&1 >/dev/null | awk '/Maximum resident set size/ { print $NF }' || true)
fi

{
    echo "# Benchmarks do minidrom"
    echo
    echo "Gerado por \`benchmark/run_benchmarks.sh\` em $(date -u '+%Y-%m-%d %H:%M UTC')."
    echo
    echo "- Ambiente: $(uname -srm)"
    if command -v lscpu >/dev/null 2>&1; then
        lscpu | grep -E 'Model name|CPU\(s\):|Thread\(s\) per core|Core\(s\) per socket' | head -n 4 | sed 's/^/- CPU: /' || true
    fi
    echo "- hyperfine: $(hyperfine --version)"
    echo "- awk: $(awk --version 2>/dev/null | head -n 1 || awk -W version 2>&1 | head -n 1)"
    echo "- perl: $(perl -e 'print $^V')"
    echo "- minidrom: $("$BIN" --version)"
    echo "- Binário minidrom: $(wc -c < "$BIN") bytes; fontes C: $(wc -c "$ROOT/minidrom.c" "$ROOT/minidrom.h" | tail -n 1)"
    if [ -n "$mini_rss" ] && [ -n "$perl_rss" ]; then
        echo "- RSS de startup (Maximum resident set size): minidrom ${mini_rss} KB; perl ${perl_rss} KB"
    fi
    echo "- Dataset sintético: $DATA"
    echo "- Linhas: $(wc -l < "$DATA"), tamanho: $(wc -c < "$DATA") bytes"
    echo "- Warmup: 1 execução por comando antes de medir; runs: $RUNS"
    echo
    echo "As tarefas comparam apenas tempo de execução nos comandos abaixo; as saídas foram checadas entre as ferramentas antes da medição."
    echo
    echo "Nota: estes números não são uma promessa geral de velocidade. Afirmamos apenas o que está medido aqui (startup, tamanho, RSS quando disponível e tarefas paralelizáveis com \`-j\`); em throughput geral, grep/awk/sed/Perl podem ser mais rápidos."
    echo
} > "$RESULTS.tmp"

bench_task() {
    title=$1
    shift
    echo "## $title" >> "$RESULTS.tmp"
    echo >> "$RESULTS.tmp"
    hyperfine --warmup 1 --runs "$RUNS" --export-markdown "$TMP/hyperfine.md" "$@" >> "$RESULTS.tmp" 2>/dev/null
    cat "$TMP/hyperfine.md" >> "$RESULTS.tmp"
    echo >> "$RESULTS.tmp"
}

bench_task "Startup (imprimir oi)" \
    --command-name minidrom "$BIN -e 'say(\"oi\");' >/dev/null" \
    --command-name perl "perl -Mfeature=say -e 'say \"oi\";' >/dev/null" \
    --command-name awk "awk 'BEGIN { print \"oi\" }' >/dev/null"

# Nota: o $n++ dentro das aspas simples precisa de \$ para não ser expandido pelo sh.
count_mini="$BIN -e 'my \$n = 0; while (<>) { \$n++; } say(\$n);' $DATA"
bench_task "Contar linhas" \
    --command-name minidrom "$count_mini >/dev/null" \
    --command-name perl "$count_perl >/dev/null" \
    --command-name awk "$count_awk >/dev/null" \
    --command-name sed "$count_sed >/dev/null" \
    --command-name grep "$count_grep >/dev/null"

bench_task "Filtrar linhas com ERROR" \
    --command-name minidrom "$filter_mini >/dev/null" \
    --command-name perl "$filter_perl >/dev/null" \
    --command-name awk "$filter_awk >/dev/null" \
    --command-name sed "$filter_sed >/dev/null" \
    --command-name grep "$filter_grep >/dev/null"

bench_task "Extrair o terceiro campo" \
    --command-name minidrom "$field_mini >/dev/null" \
    --command-name perl "$field_perl >/dev/null" \
    --command-name awk "$field_awk >/dev/null" \
    --command-name sed "$field_sed >/dev/null"

bench_task "Somar a coluna numérica" \
    --command-name minidrom "$sum_mini >/dev/null" \
    --command-name perl "$sum_perl >/dev/null" \
    --command-name awk "$sum_awk >/dev/null"

bench_task "Filtrar linhas com ERROR em paralelo" \
    --command-name 'minidrom -j1' "$BIN -n -e 'print(\$_) if (\$_ =~ /ERROR/);' $DATA >/dev/null" \
    --command-name 'minidrom -j4' "$BIN -j4 -n -e 'print(\$_) if (\$_ =~ /ERROR/);' $DATA >/dev/null" \
    --command-name grep "$filter_grep >/dev/null"

mv "$RESULTS.tmp" "$RESULTS"
echo "Resultados em $RESULTS"
