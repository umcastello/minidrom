# Demo comparativa de paralelismo (-j)

Gerada por `benchmark/run_parallel_demo.sh` em 2026-12-17 17:57 UTC.

- Ambiente: Linux 7.0.0-43-generic x86_64
- CPU: CPU(s):                                  20
- CPU: Model name:                              12th Gen Intel(R) Core(TM) i7-12700
- CPU: Thread(s) per core:                      2
- CPU: Core(s) per socket:                      12
- minidrom: minidrom 0.2.0
- Dataset: /dados/MINIPERL/benchmark/data/app.log (500000 linhas, 23414998 bytes)

## Equivalência e ordem

Comando (troque `4` por `1` para o sequencial):

```sh
/dados/MINIPERL/minidrom -j4 -n -e 'print($_) if ($_ =~ /ERROR/);' benchmark/data/app.log
```

- SHA-256 saída -j1: `aeaab37ebf6f399f6d8bdbb6d7b695ef082e631467153639f48343a447910816`
- SHA-256 saída -j4: `aeaab37ebf6f399f6d8bdbb6d7b695ef082e631467153639f48343a447910816`
- SHA-256 saída awk: `aeaab37ebf6f399f6d8bdbb6d7b695ef082e631467153639f48343a447910816`
- Resultado: `cmp` não encontrou diferenças (ordem preservada).

## Tempo no arquivo grande

Benchmark 1: minidrom -j1
  Time (mean ± σ):      41.1 ms ±   2.5 ms    [User: 39.0 ms, System: 2.0 ms]
  Range (min … max):    38.5 ms …  43.4 ms    3 runs
 
Benchmark 2: minidrom -j4
  Time (mean ± σ):      14.0 ms ±   0.4 ms    [User: 42.7 ms, System: 4.8 ms]
  Range (min … max):    13.6 ms …  14.4 ms    3 runs
 
Benchmark 3: awk
  Time (mean ± σ):      56.2 ms ±   1.7 ms    [User: 51.7 ms, System: 4.3 ms]
  Range (min … max):    54.3 ms …  57.5 ms    3 runs
 
Summary
  minidrom -j4 ran
    2.93 ± 0.20 times faster than minidrom -j1
    4.01 ± 0.17 times faster than awk
| Command | Mean [ms] | Min [ms] | Max [ms] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom -j1` | 41.1 ± 2.5 | 38.5 | 43.4 | 2.93 ± 0.20 |
| `minidrom -j4` | 14.0 ± 0.4 | 13.6 | 14.4 | 1.00 |
| `awk` | 56.2 ± 1.7 | 54.3 | 57.5 | 4.01 ± 0.17 |

## Overhead em arquivo pequeno (200 linhas)

Em arquivos pequenos, ou vindo da stdin, o paralelismo tende a não compensar: há custo de fork/temporários e, sem arquivos em `@ARGV`, o minidrom recua para sequencial.

Benchmark 1: minidrom -j1
  Time (mean ± σ):     499.4 µs ±  28.9 µs    [User: 371.5 µs, System: 212.8 µs]
  Range (min … max):   464.7 µs … 527.7 µs    5 runs
 
Benchmark 2: minidrom -j4
  Time (mean ± σ):     997.0 µs ±  47.3 µs    [User: 575.9 µs, System: 906.6 µs]
  Range (min … max):   944.1 µs … 1068.4 µs    5 runs
 
Benchmark 3: awk
  Time (mean ± σ):       1.1 ms ±   0.1 ms    [User: 0.7 ms, System: 0.5 ms]
  Range (min … max):     1.0 ms …   1.2 ms    5 runs
 
Summary
  minidrom -j1 ran
    2.00 ± 0.15 times faster than minidrom -j4
    2.22 ± 0.27 times faster than awk
| Command | Mean [µs] | Min [µs] | Max [µs] | Relative |
|:---|---:|---:|---:|---:|
| `minidrom -j1` | 499.4 ± 28.9 | 464.7 | 527.7 | 1.00 |
| `minidrom -j4` | 997.0 ± 47.3 | 944.1 | 1068.4 | 2.00 ± 0.15 |
| `awk` | 1109.1 ± 120.0 | 973.6 | 1232.4 | 2.22 ± 0.27 |

