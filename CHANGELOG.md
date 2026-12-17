# Changelog

Todas as mudanças relevantes do minidrom são registradas neste arquivo.

O formato é baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/),
e o versionamento segue [SemVer](https://semver.org/lang/pt-BR/) de forma pragmática enquanto o projeto é experimental.

## [Unreleased]

## [0.2.2] - 2026-12-17

### Fixed

- Modo paralelo `-j`: o código de saída do primeiro trabalhador que falhar agora é propagado pelo processo principal, e a concatenação da saída para nesse chunk.
- Detecção de dependências do `-j` agora varre também a lista do `sort` (capturas como `$1` ali forçam fallback sequencial).
- Regressões novas comparando `-j1` vs `-jN` em divisão por zero e captura dentro de `sort`.

## [0.2.1] - 2026-12-17

### Added

- Instalação em 1 comando via `install.sh` e binários pré-compilados Linux x86_64/aarch64 nas releases, com checksums SHA-256.
- Scripts `.dr` executáveis com shebang `#!/usr/bin/env minidrom`.
- Demo pública reproduzível do paralelismo `-j` e receitas comparativas `sed`/`awk`/minidrom testáveis.

### Fixed

- Precedência de `and`/`or` alinhada ao Perl (`and` liga mais forte que `or`) e verificada em combinação com atribuição e outros operadores.
- Coerção não destrutiva residual auditada: conversões de leitura (`sort`, índices, `substr`, limites de `split`, ranges) não reescrevem mais a variável original.
- Equivalência de `-j` ampliada: programas com capturas (inclusive via interpolação), `$a`/`$b`, `@ARGV`, `state`, leitura interna ou `exit` recuam para execução sequencial.
- Correção de vazamento/double-free ao registrar a mesma subrotina a cada iteração de `-n`.
- `<>` para de cair para stdin depois de esgotar os arquivos de `@ARGV` (evita travamento no terminal).

### Internal

- Lexer com buffer dinâmico: identificadores/strings/regex longos não truncam nem estouram a pilha.
- Falhas de alocação com erro explícito (`xmalloc`/`xrealloc`/`xstrdup`) e limites de profundidade de parser/chamadas (512).
- Índice hash por escopo de variáveis, índice hash para chaves de HV e crescimento amortizado de arrays; localização de token com cache incremental de linha/coluna.
- Contrato da linguagem explicitado no POD/README; badges de CI/release/licença e modelo de release notes.

## [0.2.0] - 2026-12-17

### Added

- Instalação em 1 comando via `install.sh` e binários pré-compilados Linux x86_64/aarch64 nas releases, com checksums SHA-256.
- Scripts `.dr` executáveis com shebang `#!/usr/bin/env minidrom`.
- Strings literais com aspas simples, sem interpolação.
- Regex no estilo Perl: `$alvo =~ /padrao/` e `$alvo !~ /padrao/`, capturas `$1`…`$9` e substituição `s///` com flags `g`/`i` (forma antiga `/padrao/ =~ $alvo` mantida por compatibilidade).
- Ferramentas de shell: `@ARGV`, `exit` com código de saída e leitura de linhas com `<>` ou `<STDIN>` definindo `$_`.
- Builtins de texto/listas: `split`, `join`, `substr`, `index`/`rindex`, `push`, `pop`, `shift`, `unshift` e `reverse`; `sort` com bloco comparador (`$a <=> $b`, `$a cmp $b`).
- Modos `-n`/`-p` de filtro e `-j N`/`--jobs=N` em paralelo por fork, com ordem preservada e fallback sequencial para programas com dependência entre linhas.
- Formas postfix idiomáticas: `... if`, `... unless`, `... while` e `... for`.
- Suíte de testes diferenciais contra o Perl 5 e receitas comparativas `sed`/`awk`/minidrom testáveis.
- Benchmarks reproduzíveis com `hyperfine`, dataset maior e demo pública do paralelismo.

### Changed

- `strict` passou a ser o padrão: variáveis novas exigem declaração com `my`/`state` (exceto `$_`/`@_` internos).
- `and`/`or` passaram a ter precedência menor que a atribuição, como no Perl; `&&`/`||` continuam mais fortes.
- Subrotinas deixaram de enxergar variáveis locais da chamadora (aproximação léxica em runtime).

### Fixed

- Lexer sem buffer fixo de 4096 bytes: identificadores/strings/regex longos usam armazenamento dinâmico, sem truncamento silencioso nem SIGSEGV.
- Coerções numéricas comuns não destroem mais a representação em string do valor original.
- Atribuições copiam arrays/hashes (inclusive elementos) em vez de compartilhá-los.
- Avisos de `undef` em contexto numérico/string com linha e coluna, sem avisos espúrios em contexto booleano/`defined`/`//`.
- Correção de vazamento de refcount na interpolação de hash encontrada com ASan.

### Internal

- Build padrão com `-O2 -g`; `-march=native` e LTO apenas como opções explícitas (`OPT_NATIVE=1`, `OPT_LTO=1`).
- Cache de regex compilada por nó da AST, leitura de linhas em blocos, cache incremental de linha/coluna, índice hash para chaves de HV e crescimento amortizado de arrays.

## [0.1.0] - 2026-12-16

### Added

- Versão inicial pública do minidrom como interpretador de um subconjunto moderno de Perl em C.
- `my`/`state`, arrays, hashes, subrotinas com `@_`, `say`/`print`, `if`/`unless`/`while`, operadores básicos, `grep`/`map`, `keys`/`values`/`sort` padrão, `defined`/`//`, range `..`, `$#array`, fat comma, `-c`, `-e`, stdin interativo com banner e mensagens de erro com linha/coluna.
- Licença GNU GPLv3, documentação em POD, `make docs`, `make install` e tarball de release com checksum.
