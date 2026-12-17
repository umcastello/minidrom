# Benchmarks do minidrom

Gerado por `benchmark/run_benchmarks.sh` em 2026-12-17 18:49 UTC.

- Ambiente: Linux 7.0.0-43-generic x86_64
- CPU: CPU(s):                                  20
- CPU: Model name:                              12th Gen Intel(R) Core(TM) i7-12700
- CPU: Thread(s) per core:                      2
- CPU: Core(s) per socket:                      12
- hyperfine: hyperfine 1.19.0
- awk: GNU Awk 5.3.2, API 4.0, PMA Avon 8-g1, (GNU MPFR 4.2.2, GNU MP 6.3.0)
- perl: v5.40.1
- minidrom: minidrom 0.2.1
- Binário minidrom: 400824 bytes; fontes C: 181663 total
- RSS de startup (Maximum resident set size): minidrom 1500 KB; perl 5952 KB
- Dataset sintético: /dados/MINIPERL/benchmark/data/app.log
- Linhas: 500000, tamanho: 23414998 bytes
- Warmup: 1 execução por comando antes de medir; runs: 3

As tarefas comparam apenas tempo de execução nos comandos abaixo; as saídas foram checadas entre as ferramentas antes da medição.

Nota: estes números não são uma promessa geral de velocidade. Afirmamos apenas o que está medido aqui (startup, tamanho, RSS quando disponível e tarefas paralelizáveis com `-j`); em throughput geral, grep/awk/sed/Perl podem ser mais rápidos.

## Startup (imprimir oi)

Benchmark 1: minidrom
  Time (mean ± σ):     488.3 µs ±   9.1 µs    [User: 293.4 µs, System: 250.0 µs]
  Range (min … max):   481.8 µs … 498.7 µs    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):       2.1 ms ±   0.1 ms    [User: 1.3 ms, System: 0.9 ms]
  Range (min … max):     2.0 ms …   2.3 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):       1.2 ms ±   0.1 ms    [User: 0.2 ms, System: 1.1 ms]
  Range (min … max):     1.1 ms …   1.2 ms    3 runs
 
Summary
  minidrom ran
    2.40 ± 0.14 times faster than awk
    4.40 ± 0.24 times faster than perl
| Command | Mean [µs] | Min [µs] | Max [µs] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 488.3 ± 9.1 | 481.8 | 498.7 | 1.00 |
| `perl` | 2148.4 ± 110.8 | 2032.8 | 2253.8 | 4.40 ± 0.24 |
| `awk` | 1169.7 ± 65.6 | 1120.4 | 1244.2 | 2.40 ± 0.14 |

## Contar linhas

Benchmark 1: minidrom
  Time (mean ± σ):      40.7 ms ±   1.9 ms    [User: 38.5 ms, System: 2.1 ms]
  Range (min … max):    38.6 ms …  41.9 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      23.4 ms ±   1.9 ms    [User: 19.8 ms, System: 3.4 ms]
  Range (min … max):    21.7 ms …  25.4 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      46.1 ms ±   4.0 ms    [User: 42.2 ms, System: 3.7 ms]
  Range (min … max):    42.9 ms …  50.6 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      15.5 ms ±   1.3 ms    [User: 11.6 ms, System: 3.7 ms]
  Range (min … max):    14.0 ms …  16.4 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     951.2 µs ±  35.5 µs    [User: 672.9 µs, System: 293.6 µs]
  Range (min … max):   917.5 µs … 988.2 µs    3 runs
 
Summary
  grep ran
   16.27 ± 1.46 times faster than sed
   24.56 ± 2.16 times faster than perl
   42.83 ± 2.54 times faster than minidrom
   48.47 ± 4.61 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 40.7 ± 1.9 | 38.6 | 41.9 | 42.83 ± 2.54 |
| `perl` | 23.4 ± 1.9 | 21.7 | 25.4 | 24.56 ± 2.16 |
| `awk` | 46.1 ± 4.0 | 42.9 | 50.6 | 48.47 ± 4.61 |
| `sed` | 15.5 ± 1.3 | 14.0 | 16.4 | 16.27 ± 1.46 |
| `grep` | 1.0 ± 0.0 | 0.9 | 1.0 | 1.00 |

## Filtrar linhas com ERROR

Benchmark 1: minidrom
  Time (mean ± σ):      49.0 ms ±   3.5 ms    [User: 47.6 ms, System: 1.3 ms]
  Range (min … max):    45.0 ms …  51.4 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      39.4 ms ±   0.4 ms    [User: 35.9 ms, System: 3.4 ms]
  Range (min … max):    39.0 ms …  39.9 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      56.8 ms ±   1.5 ms    [User: 52.4 ms, System: 4.3 ms]
  Range (min … max):    55.4 ms …  58.5 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      28.3 ms ±   1.9 ms    [User: 24.5 ms, System: 3.7 ms]
  Range (min … max):    27.1 ms …  30.6 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     726.9 µs ±  61.4 µs    [User: 267.7 µs, System: 448.8 µs]
  Range (min … max):   673.2 µs … 793.9 µs    3 runs
 
Summary
  grep ran
   38.98 ± 4.24 times faster than sed
   54.24 ± 4.62 times faster than perl
   67.47 ± 7.45 times faster than minidrom
   78.17 ± 6.94 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 49.0 ± 3.5 | 45.0 | 51.4 | 67.47 ± 7.45 |
| `perl` | 39.4 ± 0.4 | 39.0 | 39.9 | 54.24 ± 4.62 |
| `awk` | 56.8 ± 1.5 | 55.4 | 58.5 | 78.17 ± 6.94 |
| `sed` | 28.3 ± 1.9 | 27.1 | 30.6 | 38.98 ± 4.24 |
| `grep` | 0.7 ± 0.1 | 0.7 | 0.8 | 1.00 |

## Extrair o terceiro campo

Benchmark 1: minidrom
  Time (mean ± σ):     473.1 ms ±   2.4 ms    [User: 471.0 ms, System: 1.9 ms]
  Range (min … max):   471.4 ms … 475.9 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     124.1 ms ±   3.3 ms    [User: 119.3 ms, System: 4.5 ms]
  Range (min … max):   121.9 ms … 127.9 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      81.6 ms ±   3.8 ms    [User: 76.1 ms, System: 5.4 ms]
  Range (min … max):    78.8 ms …  85.9 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      1.733 s ±  0.006 s    [User: 1.728 s, System: 0.004 s]
  Range (min … max):    1.729 s …  1.739 s    3 runs
 
Summary
  awk ran
    1.52 ± 0.08 times faster than perl
    5.80 ± 0.27 times faster than minidrom
   21.23 ± 0.99 times faster than sed
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 473.1 ± 2.4 | 471.4 | 475.9 | 5.80 ± 0.27 |
| `perl` | 124.1 ± 3.3 | 121.9 | 127.9 | 1.52 ± 0.08 |
| `awk` | 81.6 ± 3.8 | 78.8 | 85.9 | 1.00 |
| `sed` | 1732.6 ± 5.6 | 1729.1 | 1739.0 | 21.23 ± 0.99 |

## Somar a coluna numérica

Benchmark 1: minidrom
  Time (mean ± σ):     557.3 ms ±  16.5 ms    [User: 554.1 ms, System: 3.0 ms]
  Range (min … max):   547.6 ms … 576.4 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     132.1 ms ±   1.6 ms    [User: 128.5 ms, System: 3.4 ms]
  Range (min … max):   130.2 ms … 133.3 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      90.7 ms ±   2.0 ms    [User: 85.8 ms, System: 4.8 ms]
  Range (min … max):    88.7 ms …  92.8 ms    3 runs
 
Summary
  awk ran
    1.46 ± 0.04 times faster than perl
    6.14 ± 0.23 times faster than minidrom
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 557.3 ± 16.5 | 547.6 | 576.4 | 6.14 ± 0.23 |
| `perl` | 132.1 ± 1.6 | 130.2 | 133.3 | 1.46 ± 0.04 |
| `awk` | 90.7 ± 2.0 | 88.7 | 92.8 | 1.00 |

## Filtrar linhas com ERROR em paralelo

Benchmark 1: minidrom -j1
  Time (mean ± σ):      43.6 ms ±   0.1 ms    [User: 39.7 ms, System: 3.7 ms]
  Range (min … max):    43.5 ms …  43.7 ms    3 runs
 
Benchmark 2: minidrom -j4
  Time (mean ± σ):      17.4 ms ±   1.0 ms    [User: 50.8 ms, System: 5.4 ms]
  Range (min … max):    16.5 ms …  18.4 ms    3 runs
 
Benchmark 3: grep
  Time (mean ± σ):     762.7 µs ±  14.2 µs    [User: 405.6 µs, System: 504.0 µs]
  Range (min … max):   752.4 µs … 779.0 µs    3 runs
 
Summary
  grep ran
   22.87 ± 1.33 times faster than minidrom -j4
   57.11 ± 1.08 times faster than minidrom -j1
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom -j1` | 43.6 ± 0.1 | 43.5 | 43.7 | 57.11 ± 1.08 |
| `minidrom -j4` | 17.4 ± 1.0 | 16.5 | 18.4 | 22.87 ± 1.33 |
| `grep` | 0.8 ± 0.0 | 0.8 | 0.8 | 1.00 |

