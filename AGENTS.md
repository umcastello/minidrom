# AGENTS.md — diretrizes para o minidrom

Este arquivo orienta humanos e agentes ao trabalhar neste repositório.

## Visão

- **minidrom** é um interpretador minimalista de um subconjunto de Perl, escrito em C.
- Nome: `mini` + dromedário (camelo de uma corcova só, contra as duas corcovas do camelo Perl) — um mini dromedário, quase um filhote.
- Autor: Ulisses Manzo Castello.
- Licença: **GNU GPLv3** (ver `LICENSE`). Código e derivados devem permanecer livres sob a mesma licença quando distribuídos.
- Projeto experimental/educacional, desenvolvido de forma incremental.

## Princípio de design

- Implementar um **subconjunto deliberado** de Perl, não “Perl completo”.
- Preferir recursos **modernos/claros** e deixar de fora recursos antigos, ambíguos ou problemáticos.
- **Fora por decisão:** `goto`, typeglobs, barewords gerais, sintaxe indireta (lista pode crescer). Exceção: bareword à esquerda de `=>` vira string.
- **Dentro/aceito quando fizer sentido:** `unless`, `!`, declaração com `my`, escapes de string, etc.
- Quando houver dúvida de semântica, preferir comportamento simples, explícito e fácil de testar.

## Estado atual (base)

### Arquitetura

- Interpretador (não compilador): lê código-fonte, monta AST e executa.
- Implementação em C: `minidrom.h` (tipos/API de SV/AV/HV) e `minidrom.c` (runtime, lexer, parser, AST, execução, `main`).
- Valores internos estilo Perl: SV/AV/HV com refcount (`sv_inc`/`sv_dec`).

### Recursos implementados

- Variáveis escalares, arrays e hashes: `my $x`, `my @a = (...)`, `my %h = ("k", "v", ...)`, com ou sem inicializador.
- Fat comma `=>` como separador de lista; bareword à esquerda vira string.
- Builtins iniciais: `keys %h`, `values %h`, `sort` padrão (strings) e `sort` com bloco comparador (`$a <=> $b`, `$a cmp $b`), `length`, `exists`, `chomp`, `lc`, `uc`, `split`, `join`, `substr`, `index`/`rindex`, `push`, `pop`, `shift`, `unshift` e `reverse`.
- Variável escalar persistente: `state $x = ...` (inicialização única por declaração).
- Atribuição e acesso: `$a = ...`, `$a[0]`, `$h{"chave"}`.
- Aritmética/comparação/concatenação: `+ - * / % . == != < > <= >=`, com literais inteiros e decimais.
- Comparações de string: `eq`, `ne`, `lt`, `le`, `gt`, `ge`; `defined` para testar `undef`.
- Incremento/decremento escalar: `$x++`, `++$x`, `$x--`, `--$x`.
- Lógica: `!` (negação unária), `&&`, `||`, `and`, `or` (com curto-circuito) e ternário `?:`.
- Valor `undef` e operador `//` (defined-or, com curto-circuito).
- Operador range `..` e último índice de array `$#array`.
- Controle de fluxo: `if` / `elsif` / `else` / `unless` / `while` / `for` / `foreach`, com `last`/`next` e formas postfix (`... if`, `... unless`, `... while`, `... for`).
- Subrotinas: `sub nome { ... }`, chamada `nome(...)`, argumentos em `@_`, `return`.
- `print(expr);` (sem quebra de linha) e `say(expr);` (com quebra de linha).
- Regex simples no estilo Perl: `$alvo =~ /padrao/` e `$alvo !~ /padrao/` (usa regex POSIX), com capturas `$1`…`$9`; a forma antiga `/padrao/ =~ $alvo` segue aceita por compatibilidade e define `$_`.
- `grep { ... } @lista` e `map { ... } @lista`.
- Comentários `#` e escapes em string: `\n`, `\t`, `\"`, `\\`, `\$` (escape desconhecido preserva o caractere).
- Strings literais com aspas simples `'...'`, sem interpolação (só `\'` e `\\` escapam).
- Interpolação de variáveis escalares em strings: `"x = $x"` (use `\$` para literal `$`); também `$a[$i]` e `$h{$k}`.
- Shebang ignorado quando termina em `/perl`, `/minidrom`, ` perl` ou ` minidrom` (ex.: `#!/usr/bin/env minidrom`).
- `use strict;` e `use warnings;` aceitos e ignorados (já são o padrão do minidrom).
- Strict por padrão: atribuição/uso exige declaração prévia com `my`/`state` (exceto `$_`/`@_` internos).
- Mensagens de erro (sintaxe e execução) com linha/coluna.
- Aviso com linha/coluna quando string não numérica é usada em operação aritmética.
- Aviso com linha/coluna quando `undef` é usado em operação numérica ou como string (mas não em contexto booleano/`defined`/`//`).
- Contexto simplificado em relação ao Perl: escalar guarda o valor como está (array stringificada por espaços, não contagem); lista vale para atribuições a `@`/`%`, argumentos e iteração.
- Escopo próximo ao léxico em runtime: subrotinas enxergam o escopo de arquivo e seus locais, não os locais da chamadora; blocos criam escopo. `and`/`or` têm precedência menor que a atribuição (como no Perl); `&&`/`||`, maior.
- Leituras numéricas comuns não destroem a string original; atribuições copiam valores/coleções (`@b = @a` é independente de `@a`).

### CLI

- `./minidrom arquivo.dr` executa arquivo.
- Sem arquivo, lê da entrada padrão; se for terminal interativo, mostra banner estilo Python (versão, build, compilador e plataforma).
- Em pipe/redirecionamento não há banner, para não poluir a saída.
- `-c` valida a sintaxe sem executar.
- `-e 'code'` executa código inline (aceita múltiplos `-e`, concatenados por linha).
- `-n`/`-p` envolvem o programa num loop implícito de leitura de linhas (`-p` imprime `$_` ao final de cada iteração).
- `-j N`/`--jobs=N` executa `-n`/`-p` em paralelo por fork sobre arquivos/chunks, preservando a ordem da saída (desligado por padrão com `-j 1`; recua para sequencial se o código usa `state`, `<>` interno, `exit`, capturas `$1`…`$9` (inclusive via interpolação em strings), `$a`/`$b` ou `@ARGV`).
- `-h` / `--help` mostra ajuda.
- `-v` / `--version` mostra versão (`MINIDROM_VERSION` em `minidrom.c`).
- `--` encerra parsing de opções.
- `@ARGV` com argumentos após arquivo/`-e`; `exit` com código de saída; leitura de linhas com `<>` (arquivos de `@ARGV` ou stdin) definindo `$_`.

### Layout do repositório

- `minidrom.c`, `minidrom.h` — código-fonte.
- `Makefile` — build e docs.
- `doc/minidrom.pod` — **fonte única** da documentação.
- `README.md` e `man/man1/minidrom.1` — gerados a partir do POD.
- `*.dr` — exemplos/testes manuais.
- `tests/` — suíte automatizada (`tests/run_tests.sh`, casos válidos/inválidos, saídas esperadas e diferenciais contra o Perl em `tests/differential/`).
- `benchmark/` — benchmarks reproduzíveis com `hyperfine` e resultados em `benchmark/results.md`.
- `CHANGELOG.md` — histórico de releases no formato Keep a Changelog; `.github/release-notes.md` é o modelo de notas de release.
- `LICENSE` — GPLv3.

## Build, teste e docs

```sh
make clean && make            # compilar
./minidrom arquivo.dr         # executar
./minidrom -c arquivo.dr      # validar sintaxe
./minidrom -e 'say "Ola";'    # executar código inline
./minidrom -h
./minidrom --version
make docs                     # regenerar README.md e man/man1/minidrom.1 a partir do POD
make test                     # rodar suíte automatizada em tests/
make install PREFIX="$HOME/.local"  # instalar binário e man page
make dist && make checksum    # tarball de release + SHA-256
```

Verificação manual útil:

```sh
man -l ./man/man1/minidrom.1
perldoc ./doc/minidrom.pod
for f in *.dr; do echo "=== $f ==="; ./minidrom "$f"; done
```

Antes de considerar uma mudança pronta: compilar sem warnings, rodar `make test` e os `.dr` de exemplo.

## Convenções para mudanças

- Manter o código C simples e portátil (gcc + libc/regex POSIX); evitar dependências desnecessárias.
- Otimizações específicas de CPU/compilador (`-march=native`, LTO, PGO, APIs não portáveis) só opcionais e desligadas por padrão; o build simples com `make` deve funcionar em outras máquinas.
- Ao adicionar recurso de linguagem: atualizar lexer/parser/AST/runtime conforme necessário, adicionar/ajustar exemplo `.dr`, atualizar `doc/minidrom.pod` e rodar `make docs`.
- Não editar `README.md` ou `man/man1/minidrom.1` manualmente (são gerados pelo POD).
- Não implementar `goto`.
- Ao alterar a versão, atualizar `MINIDROM_VERSION` em `minidrom.c` e o `--release` usado no alvo `docs` do `Makefile`.

## Próximos passos (preencher/ajustar)

<!-- Escreva abaixo as próximas prioridades e decisões de design. -->


## Referência do livro Modern Perl

Sim. Confirmei o arquivo modern-perl-fourth-edition_p1_0.pdf no diretório. Posso usá-lo como referência de princípios — sem copiar texto/código do livro. Um cuidado prático: eu não distribuiria esse PDF junto do projeto por ser obra protegida; melhor mantê-lo como referência local.
Do livro, o mais útil para o minidrom é este espírito: código Perl moderno, explícito, testável e sem armadilhas históricas. Isso já está bastante alinhado com nossas decisões: my/state, say, //, unless, fat comma apenas como exceção, sem goto, sem barewords gerais e sem sintaxe indireta.
Onde eu ajustaria a rota a partir do Modern Perl:
- Priorizar strict de verdade no futuro: hoje ignoramos e aceitamos $x = 1; sem my. O livro assume strict/warnings como base; nosso item 19 continua importante.
- Strings literais com aspas simples: hoje só temos aspas duplas com interpolação. No estilo moderno, 'literal' sem interpolação é preferível quando não há variáveis.
- Corrigir regex para a ordem Perl: $alvo =~ /padrao/, em vez da nossa forma atual /padrao/ =~ $alvo.
- Usar exists antes de acessar hash, e defined para distinguir “não existe” de “existe mas é undef” — isso reforça o item 18.
- Manter last/next como item 17, e depois pensar em formas postfix idiomáticas, como return unless ....
- Documentar divergências de contexto: o livro enfatiza contexto escalar/listar/void; no minidrom precisamos deixar claro onde simplificamos.
Minha sugestão: transformar esses pontos em uma pequena seção no AGENTS.md, algo como “Referência: Modern Perl — usar como bússola de estilo/semântica, não copiar o livro”.


## reflexão onde minidrom quer chegar

Pensei sim — e minha conclusão é: o minidrom não deve tentar vender-se como “matador de sed/awk/grep” nem como substituto do Perl completo. Isso seria uma promessa fraca demais.
O posicionamento forte é outro:
Um micro-interpretador de um subconjunto moderno de Perl, em C, leve e portátil, para scripts pequenos e pipelines de texto.
Por que alguém instalaria? Pelas mesmas razões pelas quais alguém experimenta um projeto pequeno e bem-feito:
- Instalação trivial: um binário de ~125 KB, sem dependências além de libc/regex POSIX; fonte com ~3,4 mil linhas, legível.
- Baixo custo: no teste rápido, o minidrom usou ~1,5 MB de RSS contra ~6 MB do Perl 5 só para imprimir “oi”. Isso não significa que ele seja mais rápido em loops pesados — a AST interpretada provavelmente perde para o Perl em throughput — mas significa startup leve e presença pequena.
- Sintaxe reconhecível, sem bagagem ruim: say, my, state, //, unless, foreach, grep/map, strict por padrão. Quem conhece Perl lê um script em segundos.
- Valor didático: dá para entender o interpretador inteiro, coisa impossível no Perl 5.
- Utilidade em shell: stdin, -e, -c, erros com linha/coluna e builtins de texto já tornam o one-liner mais legível que sed/awk quando há lógica, hashes, ordenação ou formatação.
Honestamente, contra as ferramentas clássicas:
Ferramenta	Onde o minidrom pode ganhar	Onde provavelmente perde
sed	lógica, hashes, estruturas, saída formatada	substituição streaming simples e velocidade bruta
awk	familiaridade Perl, grep/map, hashes, regex	loops numéricos/campos, BEGIN/END, maturidade
grep	padrão + contexto + transformação numa tacada só	velocidade de busca especializada
Perl 5	tamanho, simplicidade, auditabilidade, portabilidade	ecossistema, Unicode, OO, referências, módulos, performance madura
Ou seja: a vitória plausível não é “mais rápido que grep em tudo”, e sim “mais rápido para escrever e entender certo um script pequeno de texto”, num binário minúsculo.
Por onde eu seguiria
1. Polir para publicação antes de expandir muito
- README com pitch claro, instalação em 1 comando, 3 exemplos úteis e limitações honestas.
- make install/uninstall, tarball e binários de release com checksum.
- Tirar do repositório público o PDF do livro, minidrom.c_BAK, .o e binário versionado; manter só fonte, testes, docs e licença.
- CI simples: build sem warnings, make test, ASan.
2. Virar ferramenta de shell de verdade
- @ARGV, códigos de saída/exit, leitura de linhas;
- split, join, substr, index, push/pop/shift/unshift;
- regex no estilo Perl ($alvo =~ /padrao/), substituição s/// e capturas;
- sort com bloco comparador ($a <=> $b);
- modos tipo -n/-p para one-liners de filtro.
3. Provar os diferenciais
- Benchmarks públicos e sóbrios: tamanho do binário, tempo de startup, memória e tarefas reais de texto comparadas a Perl/awk/sed.
- Receitas prontas no README: contar linhas, extrair campo, filtrar log, somar coluna, gerar relatório de hash ordenado.
Minha recomendação estratégica: não perseguir o Perl completo. Persiga isto: “Perl moderno, mínimo, para quem quer escrever filtros de texto legíveis sem carregar a linguagem inteira.” Se o minidrom for excelente nisso — leve, rápido de instalar, previsível e útil — ele já tem motivo para existir e para ser testado.


## Tentar melhorar a velocidade em comparação ao sed, awk e grep, mas sem promessas usando a inteligência e o bom senso

Minha recomendação de rota:
1. Primeiro otimizar single-thread e medir com perf/benchmarks maiores. Isso pode dar vários×, mas ainda sem promessa de bater o grep.
2. Depois, se fizer sentido, um modo opcional tipo -j N para filtros paralelos sobre arquivos/chunks, desligado por padrão.
3. Não vender “mais rápido que grep/awk” como promessa geral. O diferencial crível continua sendo: startup ~0,4 ms, binário pequeno, sem dependências, sintaxe Perl moderna e previsível — e, possivelmente, bom desempenho multicore em tarefas grandes e paralelizáveis, se provado em benchmark.

## Ordem de prioridade e sequencia numérica

- [1 ] `say` (concluído)
- [2 ] `-c` (validar sintaxe sem executar) (concluído)
- [3 ] Ignorar arquivo fonte perl con shebang terminado com /perl (concluído)
- [4 ] Levar em conta shebang terminado cm /minidrom (concluído)
- [5 ] ignorar "use strict" pois já é o padrão do miniper (concluído)
- [6 ] ignorar "use warnings" pois já é o padrão do minidrom (concluído)
- [7 ] a ideia do minidrom e ter um código Perl moderno baseado nas premissas do livro Modern Perl quarta edição para semantica da linguagem e estilo do código
- [8 ] `-e 'code'` (executar código inline) (concluído)
- [9 ] operador `//` (defined-or) (concluído)
- [10 ] `state` (concluído)
- [11 ] mensagens de erro com linha/coluna (concluído)
- 12 Suíte automatizada de testes — make test comparando saída do minidrom com saída esperada; incluir casos válidos e inválidos. Esse é o passo de maior valor agora. (concluído)
- 13 Declarações sem inicializador — aceitar my $x;, my @a;, my %h;, alinhando com Perl e reduzindo surpresas. (concluído)
- 14 Operadores lógicos e ternário — &&, ||, and, or, ?:. São muito usados e encaixam bem no parser atual. (concluído)
- 15 Comparações de string — eq, ne, lt, le, gt, ge, além de defined. (concluído)
- 16 for e foreach — provavelmente o próximo grande salto de expressividade. (concluído)
- 17 last e next — complementam loops de forma natural. (concluído)
- 18 Funções embutidas úteis — length, keys, values, exists, chomp, lc, uc, conforme a direção do subconjunto. (concluído)
- 19 Revisão de strict — ou continuar ignorando explicitamente, ou começar a exigir declaração com my/state. Isso é decisão de produto; minha recomendação é transformar em prioridade explícita, porque muda a experiência do usuário. (concluído: strict é o padrão)
- 20 Polir para publicação no GitHub — README com pitch claro, instalação em 1 comando, exemplos úteis e limitações honestas; `make install`/`uninstall`; tarball/binários de release com checksum; CI simples (build sem warnings, `make test`, ASan); manter fora do repositório público o PDF do livro, `minidrom.c_BAK`, `.o` e binário versionado. (concluído)
- 21 Strings literais com aspas simples — aceitar `'literal'` sem interpolação, preferindo aspas simples quando não há variáveis, no estilo do Modern Perl. (concluído)
- 22 Regex no estilo Perl — corrigir/suportar a ordem `$alvo =~ /padrao/`; depois substituição `s///` e capturas (`$1`, `$2`, ...), mantendo o comportamento atual documentado ou migrando com teste de compatibilidade. (concluído)
- 23 Ferramenta de shell: entrada/saída — `@ARGV`, códigos de saída/`exit`, leitura de linhas (`while (<>)` / `$_`) e modos de filtro. (concluído)
- 24 Builtins de texto/listas — `split`, `join`, `substr`, `index`/`rindex`, `push`, `pop`, `shift`, `unshift` e `reverse`, conforme a direção do subconjunto. (concluído)
- 25 `sort` com bloco comparador — suportar `$a <=> $b` e `$a cmp $b` para ordenação numérica e por valor de hash. (concluído)
- 26 Modos tipo `-n`/`-p` — envolver o programa num loop implícito sobre as linhas de entrada (`-p` imprimindo `$_` ao final de cada iteração), para one-liners de filtro estilo Perl. (concluído)
- 27 Formas postfix idiomáticas — modificadores de statement (`... if`, `... unless`, `... while`, `... for`), como `return unless ...`, quando fizerem sentido no subconjunto. (concluído)
- 28 Contexto e warnings de `undef` — documentar onde o minidrom simplifica contexto escalar/lista/void e avaliar avisos de uso de `undef` em string/operação numérica. (concluído)
- 29 Benchmarks e receitas públicas — medir tamanho do binário, startup, memória e tarefas reais de texto contra Perl/awk/sed; publicar receitas no README (contar linhas, extrair campo, filtrar log, somar coluna, relatório de hash ordenado) sem prometer vencer grep/awk em throughput geral. (concluído) Vamos usar os comandos time e hyperfine já instalados no meu linux ubuntu 26.04 para comparar os benchmarks entre sed, awk, grep, minidrom, Perl. Vamos usar esse teste dessa URL para fazer os testes: https://karandeepsingh.ca/posts/sed-vs-awk-vs-grep/ e vamos usar os logs dessa outra URL https://github.com/logpai/loghub, Dica de ouro: Rode cada comando uma vez antes de começar a medir. Na primeira leitura, o Linux carrega o arquivo do disco para a memória RAM (Page Cache). Se você não fizer isso, o primeiro comando parecerá muito mais lento por culpa do disco, e não da ferramenta. crie um subdiretorio ./benchmark para esses testes e benchmarks
- 30 Otimização single-thread — compilar com `-O2` por padrão (mantendo `-g`), medir antes/depois com `hyperfine`/`perf`, e só então otimizar os gargalos provados (cache de regex compilada nos nós AST, leitura em blocos, menos alocações/`strdup` por linha, busca de variáveis/hash mais rápida), sem perder simplicidade nem portabilidade. (concluído)
- 31 Benchmarks maiores e perfil — ampliar o dataset de benchmark (arquivos grandes o bastante para dominar startup/page cache), rodar cada comando uma vez antes de medir, registrar ambiente/CPU e evitar conclusões a partir de microbenchmarks pequenos. (concluído)
- 32 Fast paths SIMD/glibc — usar `memchr`/`memmem` e leitura em buffer para buscas literais, split por espaço e conversões simples quando isso for mais rápido que regex/interpretação, mantendo o comportamento documentado. (concluído)
- 33 Paralelismo opcional `-j N` — modo desligado por padrão para filtros/mapas paralelizáveis sobre arquivos ou chunks, preservando a ordem da saída e o determinismo; começar por fork de processos ou workers por arquivo, nunca por threads compartilhando o runtime sem auditoria. (concluído)
- 34 Sem promessas de velocidade — só afirmar vantagens comprovadas em `benchmark/results.md` (startup, tamanho, memória e, se provado, tarefas grandes paralelizáveis); não vender “mais rápido que grep/awk” como promessa geral. (concluído)
- 35 Portabilidade das otimizações — qualquer uso de `-march=native`, LTO, PGO ou APIs específicas de CPU deve ser opcional, documentado e não pode bloquear build simples com `make` em outras máquinas. (concluído)
- 36 Revisão de riscos do paralelismo — só avançar se não comprometer simplicidade/auditabilidade: sem races, sem apagar `@ARGV` ou alterar ordem de saída, com fallback single-thread equivalente e testes comparando `-j 1` vs `-j N`. (concluído)
- 37 Limites do lexer (pausa de novas features até concluir 37–41) — eliminar buffer fixo de 4096 bytes sem checagem: identificadores/strings longos devem usar armazenamento dinâmico ou erro explícito; nunca truncar silenciosamente nem causar SIGSEGV. Adicionar regressão com identificador/string >4096. (concluído)
- 38 Conversões não destrutivas e cópia de coleções — leitura numérica não pode destruir a representação em string (ex.: `"001" + 1` preserva `$codigo eq "001"`); definir e implementar cópia real de arrays/hashes na atribuição (ex.: `@b = @a` independente de `@a`), inclusive nos elementos. (concluído)
- 39 Escopo e precedência especificados — decidir/documentar escopo léxico vs dinâmico atual e a precedência de `and`/`or` frente à atribuição (ex.: `$x = 1 and 0`); alinhar ao Perl ou documentar a divergência com testes nomeados. (concluído)
- 40 Equivalência do paralelismo — restringir/documentar `-j` apenas para programas independentes por linha/chunk; dependências entre linhas (capturas `$1`…`$9`, globais mutáveis, estado) devem ter fallback sequencial, aviso ou erro explícito. Testes `-j 1` vs `-j N` obrigatórios para os casos suportados. (concluído)
- 41 Testes diferenciais contra Perl — ampliar a suíte com casos comparados ao Perl para os comportamentos que o minidrom promete preservar (coerção, cópia, escopo, precedência, `undef`, contexto), separando divergências deliberadas e documentadas. (concluído)
- 42 Escalabilidade interna (depois da semântica) — localização de token sem varrer a fonte inteira por token, tabelas hash para variáveis/chaves em vez de busca linear e crescimento amortizado de arrays, mantendo simplicidade e portabilidade. (concluído)
- 43 Marketing/posicionamento no README — tagline clara (“Perl moderno, legível e previsível, em um único binário pequeno e sem dependências”), seção “Por que minidrom?” e “quando preferir awk/sed ou Perl completo”, com o nicho explícito de filtros de texto legíveis e seguros. (concluído)
- 44 Shebang first-class — garantir e testar `#!/usr/bin/env minidrom` como caminho recomendado para scripts `.dr` executáveis após `make install`, incluindo exemplos executáveis no README. (concluído)
- 45 Instalação em 1 comando e binários pré-compilados — publicar artefatos Linux x86_64/aarch64 (ou instruções equivalentes) com checksum, sem transformar o `PATH`/instalador global em pré-requisito para compilar do fonte. (concluído)
- 46 Demo comparativa de paralelismo — exemplo público e honesto de `-j` em log grande (ordem preservada, saída equivalente a `-j1`) com comparação a `awk` sequencial, deixando claro overhead em arquivos pequenos/stdin. (concluído)
- 47 Polimento pós-avaliação externa — silenciar/corrigir o warning de compilação no caminho `-j` (validar/limitar `jobs` dentro da função paralela) e decidir sobre defaults estilo Perl para `split` sem argumentos (documentar ou alinhar). (concluído)
- 48 Receitas comparativas sed/awk/minidrom — mesmo problema em três linguagens lado a lado para evidenciar legibilidade sem alegar throughput geral; manter receitas reproduzíveis/testáveis. (concluído)
- 49 Ergonomia de release — modelo de release notes, changelog ao estilo Keep a Changelog e badges (CI/release/licença) no README, atualizando sempre a partir das evidências, não de promessas. (concluído)
- 50 Precedência de `and`/`or` — corrigir para `and` ligar mais forte que `or` (ex.: `1 or 0 and 0` vale 1), verificando também combinações com atribuição, ternário e operadores lógicos simbólicos. (concluído)
- 51 Coerção não destrutiva residual — concluir a auditoria de conversões: sort com comparador, índices, `substr`, limites de `split`, ranges e demais `sv_2iv`/`sv_2nv`/`sv_2pv` não podem reescrever a variável original (ex.: `"001"` preservado após sort numérico). (concluído)
- 52 Testes diferenciais ampliados — ampliar comparações com Perl para combinações de operadores, sort, cópias de coleções, escopo e efeitos colaterais; comparar também status/erros e avisos relevantes (com normalização do texto), além da saída. (concluído)
- 53 Equivalência de `-j` ampliada — ampliar testes `-j1` vs `-jN` para programas com dependência entre linhas (capturas via interpolação inclusive, globais mutáveis, subs com estado) e garantir fallback sequencial ou erro explícito quando a equivalência não puder ser preservada. (concluído)
- 54 Contrato da linguagem documentado — explicitar no POD/README quais comportamentos seguem o Perl e quais são simplificações deliberadas (escopo em runtime, contexto escalar/lista, cópias, regex POSIX, ordem de hash sem sort), sempre com exemplos curtos. (concluído)
- 55 Robustez e escalabilidade residual — tratar falhas de alocação com erro explícito, revisar limites de entrada/recursão (parser e avaliador) e avaliar tabela hash de símbolos para acelerar a busca de variáveis, que ainda é linear por escopo. (concluído)
- 56 Rodada de amadurecimento — pausar novas features de linguagem até fechar os itens 57–60; priorizar correção, testes e documentação do comportamento já existente (baseado na avaliação externa da v0.2.2: aprovada para uso experimental, ainda não para produção/processamento crítico).
- 57 Equivalência de `-j` com erros — ampliar testes `-j1` vs `-jN` incluindo erros em diferentes linhas/chunks, saída parcial até a falha, código de saída e mensagens/stderr; definir e implementar o contrato (ex.: parar concatenação no chunk falho, não duplicar diagnósticos) antes de recomendar `-j` além de filtros independentes.
- 58 Sanitizadores e entradas inesperadas — rodar ASan/UBSan (e TSan/MSan onde viável) sobre suíte e casos gerados em CI; fuzz leve de lexer/parser com entradas truncadas, aleatórias e muito longas; revisar limites de entrada (linhas/arquivos grandes, aninhamento) sem crash, hang ou truncamento silencioso.
- 59 Diferenciais contínuos contra Perl — ampliar os casos nos pontos do contrato (operadores combinados, sort, cópias, escopo, efeitos colaterais, erros/avisos normalizados) e manter a lista de divergências deliberadas atualizada; novos comportamentos prometidos só entram com caso diferencial correspondente.
- 60 Critérios para além do experimental — checklist objetivo antes de recomendar produção: sem crashes sob fuzz curto e entradas grandes, ASan/UBSan limpos na suíte/casos gerados, equivalência `-j` provada nos casos suportados, docs/benchmarks consistentes com o comportamento real. 


