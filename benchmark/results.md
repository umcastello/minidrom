# Benchmarks do minidrom

Gerado por `benchmark/run_benchmarks.sh` em 2026-12-17 19:35 UTC.

- Ambiente: Linux 7.0.0-43-generic x86_64
- CPU: CPU(s):                                  20
- CPU: Model name:                              12th Gen Intel(R) Core(TM) i7-12700
- CPU: Thread(s) per core:                      2
- CPU: Core(s) per socket:                      12
- hyperfine: hyperfine 1.19.0
- awk: GNU Awk 5.3.2, API 4.0, PMA Avon 8-g1, (GNU MPFR 4.2.2, GNU MP 6.3.0)
- perl: v5.40.1
- minidrom: minidrom 0.2.2
- Binário minidrom: 401400 bytes; fontes C: 182257 total
- RSS de startup (Maximum resident set size): minidrom 1692 KB; perl 6024 KB
- Dataset sintético: /dados/MINIPERL/benchmark/data/app.log
- Linhas: 500000, tamanho: 23414998 bytes
- Warmup: 1 execução por comando antes de medir; runs: 3

As tarefas comparam apenas tempo de execução nos comandos abaixo; as saídas foram checadas entre as ferramentas antes da medição.

Nota: estes números não são uma promessa geral de velocidade. Afirmamos apenas o que está medido aqui (startup, tamanho, RSS quando disponível e tarefas paralelizáveis com `-j`); em throughput geral, grep/awk/sed/Perl podem ser mais rápidos.

## Startup (imprimir oi)

Benchmark 1: minidrom
  Time (mean ± σ):     477.1 µs ±  47.5 µs    [User: 189.8 µs, System: 317.7 µs]
  Range (min … max):   427.2 µs … 521.8 µs    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):       2.0 ms ±   0.1 ms    [User: 0.8 ms, System: 1.3 ms]
  Range (min … max):     1.9 ms …   2.1 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):     976.0 µs ± 157.5 µs    [User: 321.3 µs, System: 931.1 µs]
  Range (min … max):   798.2 µs … 1098.2 µs    3 runs
 
Summary
  minidrom ran
    2.05 ± 0.39 times faster than awk
    4.22 ± 0.46 times faster than perl
| Command | Mean [µs] | Min [µs] | Max [µs] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 477.1 ± 47.5 | 427.2 | 521.8 | 1.00 |
| `perl` | 2013.6 ± 88.9 | 1923.5 | 2101.3 | 4.22 ± 0.46 |
| `awk` | 976.0 ± 157.5 | 798.2 | 1098.2 | 2.05 ± 0.39 |

## Contar linhas

Benchmark 1: minidrom
  Time (mean ± σ):      36.7 ms ±   2.3 ms    [User: 31.7 ms, System: 4.9 ms]
  Range (min … max):    34.8 ms …  39.3 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      22.2 ms ±   0.8 ms    [User: 17.0 ms, System: 4.9 ms]
  Range (min … max):    21.4 ms …  23.0 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      49.3 ms ±   3.3 ms    [User: 43.7 ms, System: 5.3 ms]
  Range (min … max):    45.6 ms …  51.7 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      15.5 ms ±   0.8 ms    [User: 11.4 ms, System: 4.0 ms]
  Range (min … max):    14.6 ms …  16.0 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     824.3 µs ±  14.2 µs    [User: 401.2 µs, System: 399.6 µs]
  Range (min … max):   815.3 µs … 840.6 µs    3 runs
 
Summary
  grep ran
   18.81 ± 1.05 times faster than sed
   26.88 ± 1.07 times faster than perl
   44.57 ± 2.86 times faster than minidrom
   59.76 ± 4.09 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 36.7 ± 2.3 | 34.8 | 39.3 | 44.57 ± 2.86 |
| `perl` | 22.2 ± 0.8 | 21.4 | 23.0 | 26.88 ± 1.07 |
| `awk` | 49.3 ± 3.3 | 45.6 | 51.7 | 59.76 ± 4.09 |
| `sed` | 15.5 ± 0.8 | 14.6 | 16.0 | 18.81 ± 1.05 |
| `grep` | 0.8 ± 0.0 | 0.8 | 0.8 | 1.00 |

## Filtrar linhas com ERROR

Benchmark 1: minidrom
  Time (mean ± σ):      46.8 ms ±   2.7 ms    [User: 43.3 ms, System: 3.4 ms]
  Range (min … max):    44.5 ms …  49.9 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):      38.4 ms ±   2.4 ms    [User: 33.8 ms, System: 4.4 ms]
  Range (min … max):    36.3 ms …  41.0 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      56.0 ms ±   1.3 ms    [User: 50.8 ms, System: 5.1 ms]
  Range (min … max):    55.0 ms …  57.5 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      29.9 ms ±   0.7 ms    [User: 27.1 ms, System: 2.7 ms]
  Range (min … max):    29.1 ms …  30.4 ms    3 runs
 
Benchmark 5: grep
  Time (mean ± σ):     833.1 µs ±  22.3 µs    [User: 426.8 µs, System: 576.2 µs]
  Range (min … max):   817.9 µs … 858.7 µs    3 runs
 
Summary
  grep ran
   35.91 ± 1.29 times faster than sed
   46.09 ± 3.08 times faster than perl
   56.23 ± 3.61 times faster than minidrom
   67.25 ± 2.37 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 46.8 ± 2.7 | 44.5 | 49.9 | 56.23 ± 3.61 |
| `perl` | 38.4 ± 2.4 | 36.3 | 41.0 | 46.09 ± 3.08 |
| `awk` | 56.0 ± 1.3 | 55.0 | 57.5 | 67.25 ± 2.37 |
| `sed` | 29.9 ± 0.7 | 29.1 | 30.4 | 35.91 ± 1.29 |
| `grep` | 0.8 ± 0.0 | 0.8 | 0.9 | 1.00 |

## Extrair o terceiro campo

Benchmark 1: minidrom
  Time (mean ± σ):     471.7 ms ±   0.5 ms    [User: 469.0 ms, System: 2.5 ms]
  Range (min … max):   471.1 ms … 472.1 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     123.0 ms ±   0.4 ms    [User: 119.0 ms, System: 3.8 ms]
  Range (min … max):   122.5 ms … 123.2 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      83.1 ms ±   4.4 ms    [User: 78.3 ms, System: 4.6 ms]
  Range (min … max):    78.1 ms …  86.4 ms    3 runs
 
Benchmark 4: sed
  Time (mean ± σ):      1.756 s ±  0.034 s    [User: 1.751 s, System: 0.005 s]
  Range (min … max):    1.734 s …  1.796 s    3 runs
 
Summary
  awk ran
    1.48 ± 0.08 times faster than perl
    5.67 ± 0.30 times faster than minidrom
   21.13 ± 1.19 times faster than sed
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 471.7 ± 0.5 | 471.1 | 472.1 | 5.67 ± 0.30 |
| `perl` | 123.0 ± 0.4 | 122.5 | 123.2 | 1.48 ± 0.08 |
| `awk` | 83.1 ± 4.4 | 78.1 | 86.4 | 1.00 |
| `sed` | 1756.4 ± 34.1 | 1733.8 | 1795.7 | 21.13 ± 1.19 |

## Somar a coluna numérica

Benchmark 1: minidrom
  Time (mean ± σ):     544.8 ms ±  14.0 ms    [User: 540.9 ms, System: 3.7 ms]
  Range (min … max):   533.9 ms … 560.6 ms    3 runs
 
Benchmark 2: perl
  Time (mean ± σ):     135.5 ms ±   0.2 ms    [User: 130.4 ms, System: 4.9 ms]
  Range (min … max):   135.3 ms … 135.8 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      93.4 ms ±   2.4 ms    [User: 90.3 ms, System: 3.0 ms]
  Range (min … max):    91.3 ms …  96.1 ms    3 runs
 
Summary
  awk ran
    1.45 ± 0.04 times faster than perl
    5.83 ± 0.21 times faster than minidrom
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom` | 544.8 ± 14.0 | 533.9 | 560.6 | 5.83 ± 0.21 |
| `perl` | 135.5 ± 0.2 | 135.3 | 135.8 | 1.45 ± 0.04 |
| `awk` | 93.4 ± 2.4 | 91.3 | 96.1 | 1.00 |

## Filtrar linhas com ERROR em paralelo

Benchmark 1: minidrom -j1
  Time (mean ± σ):      44.6 ms ±   0.5 ms    [User: 40.3 ms, System: 4.2 ms]
  Range (min … max):    44.0 ms …  45.0 ms    3 runs
 
Benchmark 2: minidrom -j4
  Time (mean ± σ):      18.4 ms ±   0.2 ms    [User: 52.6 ms, System: 6.3 ms]
  Range (min … max):    18.3 ms …  18.6 ms    3 runs
 
Benchmark 3: grep
  Time (mean ± σ):     973.7 µs ± 239.9 µs    [User: 431.1 µs, System: 516.2 µs]
  Range (min … max):   799.7 µs … 1247.3 µs    3 runs
 
Summary
  grep ran
   18.93 ± 4.67 times faster than minidrom -j4
   45.84 ± 11.31 times faster than minidrom -j1
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom -j1` | 44.6 ± 0.5 | 44.0 | 45.0 | 45.84 ± 11.31 |
| `minidrom -j4` | 18.4 ± 0.2 | 18.3 | 18.6 | 18.93 ± 4.67 |
| `grep` | 1.0 ± 0.2 | 0.8 | 1.2 | 1.00 |

