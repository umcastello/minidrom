# Benchmarks do minidrom

Gerado por `benchmark/run_benchmarks.sh` em 2026-12-17 12:37 UTC.

- Ambiente: Linux 7.0.0-43-generic x86_64
- CPU: CPU(s):                                  20
- CPU: Model name:                              12th Gen Intel(R) Core(TM) i7-12700
- CPU: Thread(s) per core:                      2
- CPU: Core(s) per socket:                      12
- hyperfine: hyperfine 1.19.0
- awk: GNU Awk 5.3.2, API 4.0, PMA Avon 8-g1, (GNU MPFR 4.2.2, GNU MP 6.3.0)
- perl: v5.40.1
- minidrom: minidrom 0.1.0
- Binário minidrom: 351672 bytes; fontes C: 162945 total
- RSS de startup (Maximum resident set size): minidrom 1640 KB; perl 6032 KB
- Dataset sintético: /dados/MINIPERL/benchmark/data/app.log
- Linhas: 500000, tamanho: 23414998 bytes
- Warmup: 1 execução por comando antes de medir; runs: 3

As tarefas comparam apenas tempo de execução nos comandos abaixo; as saídas foram checadas entre as ferramentas antes da medição.

Nota: estes números não são uma promessa geral de velocidade. Afirmamos apenas o que está medido aqui (startup, tamanho, RSS quando disponível e tarefas paralelizáveis com `-j`); em throughput geral, grep/awk/sed/Perl podem ser mais rápidos.

## Startup (imprimir oi)

Benchmark 1: minidrom
  Time (mean ± σ):     551.4 µs ±  88.9 µs    [User: 419.3 µs, System: 200.9 µs]
  Range (min … max):   494.8 µs … 654.0 µs    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):       2.2 ms ±   0.1 ms    [User: 1.3 ms, System: 1.0 ms]
  Range (min … max):     2.1 ms …   2.3 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):       1.2 ms ±   0.1 ms    [User: 0.7 ms, System: 0.6 ms]
  Range (min … max):     1.1 ms …   1.2 ms    3 runs
 
Summary
  minidrom ran
    2.11 ± 0.35 times faster than awk
    3.99 ± 0.66 times faster than perl
| Command | Mean [µs] | Min [µs] | Max [µs] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 551.4 ± 88.9 | 494.8 | 654.0 | 1.00 |
| `perl` | 2199.5 ± 73.5 | 2123.0 | 2269.4 | 3.99 ± 0.66 |
| `awk` | 1163.7 ± 54.7 | 1116.4 | 1223.5 | 2.11 ± 0.35 |

## Contar linhas

Benchmark 1: minidrom
  Time (mean ± σ):      70.1 ms ±   0.7 ms    [User: 66.6 ms, System: 3.4 ms]
  Range (min … max):    69.7 ms …  71.0 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      24.5 ms ±   2.6 ms    [User: 20.6 ms, System: 3.8 ms]
  Range (min … max):    21.8 ms …  27.0 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      44.1 ms ±   1.6 ms    [User: 40.6 ms, System: 3.3 ms]
  Range (min … max):    42.3 ms …  45.1 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      14.8 ms ±   1.5 ms    [User: 10.4 ms, System: 4.3 ms]
  Range (min … max):    13.6 ms …  16.4 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     864.5 µs ±  23.7 µs    [User: 680.3 µs, System: 364.5 µs]
  Range (min … max):   842.2 µs … 889.4 µs    3 runs
 
Summary
  grep ran
   17.08 ± 1.75 times faster than sed
   28.30 ± 3.11 times faster than perl
   50.98 ± 2.30 times faster than awk
   81.12 ± 2.38 times faster than minidrom
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 70.1 ± 0.7 | 69.7 | 71.0 | 81.12 ± 2.38 |
| `perl` | 24.5 ± 2.6 | 21.8 | 27.0 | 28.30 ± 3.11 |
| `awk` | 44.1 ± 1.6 | 42.3 | 45.1 | 50.98 ± 2.30 |
| `sed` | 14.8 ± 1.5 | 13.6 | 16.4 | 17.08 ± 1.75 |
| `grep` | 0.9 ± 0.0 | 0.8 | 0.9 | 1.00 |

## Filtrar linhas com ERROR

Benchmark 1: minidrom
  Time (mean ± σ):      41.1 ms ±   0.1 ms    [User: 37.8 ms, System: 3.1 ms]
  Range (min … max):    40.9 ms …  41.2 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      41.4 ms ±   1.5 ms    [User: 36.3 ms, System: 4.9 ms]
  Range (min … max):    39.6 ms …  42.2 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      56.2 ms ±   1.5 ms    [User: 52.2 ms, System: 3.8 ms]
  Range (min … max):    54.5 ms …  57.6 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      28.3 ms ±   1.7 ms    [User: 25.6 ms, System: 2.6 ms]
  Range (min … max):    26.7 ms …  30.0 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     806.0 µs ±  41.5 µs    [User: 250.9 µs, System: 654.8 µs]
  Range (min … max):   765.0 µs … 848.0 µs    3 runs
 
Summary
  grep ran
   35.13 ± 2.76 times faster than sed
   50.95 ± 2.63 times faster than minidrom
   51.31 ± 3.25 times faster than perl
   69.68 ± 4.05 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 41.1 ± 0.1 | 40.9 | 41.2 | 50.95 ± 2.63 |
| `perl` | 41.4 ± 1.5 | 39.6 | 42.2 | 51.31 ± 3.25 |
| `awk` | 56.2 ± 1.5 | 54.5 | 57.6 | 69.68 ± 4.05 |
| `sed` | 28.3 ± 1.7 | 26.7 | 30.0 | 35.13 ± 2.76 |
| `grep` | 0.8 ± 0.0 | 0.8 | 0.8 | 1.00 |

## Extrair o terceiro campo

Benchmark 1: minidrom
  Time (mean ± σ):     312.4 ms ±   2.3 ms    [User: 309.1 ms, System: 3.2 ms]
  Range (min … max):   309.9 ms … 314.4 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     124.2 ms ±   4.0 ms    [User: 119.6 ms, System: 4.4 ms]
  Range (min … max):   121.2 ms … 128.7 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      78.1 ms ±   1.9 ms    [User: 72.5 ms, System: 5.5 ms]
  Range (min … max):    76.4 ms …  80.2 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      1.703 s ±  0.005 s    [User: 1.695 s, System: 0.007 s]
  Range (min … max):    1.698 s …  1.706 s    3 runs
 
Summary
  awk ran
    1.59 ± 0.06 times faster than perl
    4.00 ± 0.10 times faster than minidrom
   21.79 ± 0.53 times faster than sed
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 312.4 ± 2.3 | 309.9 | 314.4 | 4.00 ± 0.10 |
| `perl` | 124.2 ± 4.0 | 121.2 | 128.7 | 1.59 ± 0.06 |
| `awk` | 78.1 ± 1.9 | 76.4 | 80.2 | 1.00 |
| `sed` | 1702.9 ± 4.6 | 1697.6 | 1705.7 | 21.79 ± 0.53 |

## Somar a coluna numérica

Benchmark 1: minidrom
  Time (mean ± σ):     363.4 ms ±   0.8 ms    [User: 358.2 ms, System: 5.0 ms]
  Range (min … max):   362.9 ms … 364.3 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     133.7 ms ±   1.5 ms    [User: 129.9 ms, System: 3.5 ms]
  Range (min … max):   131.9 ms … 134.5 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      93.3 ms ±   2.0 ms    [User: 89.1 ms, System: 4.1 ms]
  Range (min … max):    91.9 ms …  95.6 ms    3 runs
 
Summary
  awk ran
    1.43 ± 0.03 times faster than perl
    3.89 ± 0.08 times faster than minidrom
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 363.4 ± 0.8 | 362.9 | 364.3 | 3.89 ± 0.08 |
| `perl` | 133.7 ± 1.5 | 131.9 | 134.5 | 1.43 ± 0.03 |
| `awk` | 93.3 ± 2.0 | 91.9 | 95.6 | 1.00 |

## Filtrar linhas com ERROR em paralelo

Benchmark 1: minidrom -j1
  Time (mean ± σ):      40.8 ms ±   1.7 ms    [User: 37.0 ms, System: 3.7 ms]
  Range (min … max):    39.7 ms …  42.8 ms    3 runs
 
Benchmark 2: minidrom -j4
  Time (mean ± σ):      16.4 ms ±   1.8 ms    [User: 46.8 ms, System: 5.2 ms]
  Range (min … max):    14.3 ms …  17.8 ms    3 runs
 
Benchmark 3: grep
  Time (mean ± σ):     833.6 µs ±  42.3 µs    [User: 403.4 µs, System: 565.8 µs]
  Range (min … max):   786.0 µs … 866.7 µs    3 runs
 
Summary
  grep ran
   19.68 ± 2.41 times faster than minidrom -j4
   48.96 ± 3.22 times faster than minidrom -j1
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom -j1` | 40.8 ± 1.7 | 39.7 | 42.8 | 48.96 ± 3.22 |
| `minidrom -j4` | 16.4 ± 1.8 | 14.3 | 17.8 | 19.68 ± 2.41 |
| `grep` | 0.8 ± 0.0 | 0.8 | 0.9 | 1.00 |

