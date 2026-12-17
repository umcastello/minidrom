# Perfil do minidrom

Ambiente: i7-12700, Linux x86_64, dataset sintético em `benchmark/data/app.log`.

## Observações

- `perf record` não pôde ser usado nesta máquina como usuário comum: `/proc/sys/kernel/perf_event_paranoid = 4` bloqueia eventos de CPU sem `CAP_PERFMON`/`sudo`.
- Como alternativa, o perfil por chamadas com `gprof` (binário temporário com `-pg -O2`) foi usado apenas para localizar gargalos de chamadas, não como medida precisa de tempo.

## Gargalos encontrados antes da otimização de capturas

No filtro `while (<>) { print($_) if ($_ =~ /ERROR/); }` sobre ~1M de linhas repetidas:

- `var_guardar`: ~10 milhões de chamadas — 1 por linha para `$_` e 9 por match para limpar `$1`…`$9`;
- `definir_capturas`: chamada por match mesmo quando o padrão não tem grupos;
- `escopo_empilhar`/`escopo_desempilhar`: chamados por iteração do bloco.

## Ajuste aplicado (item 30/31)

- `definir_capturas` passou a receber o número de grupos (`re_nsub`) e a evitar regravações quando as capturas já estão limpas; atribuir manualmente a `$1`…`$9` invalida esse atalho via `var_guardar`.
- Resultado no mesmo filtro (500 mil linhas): chamadas a `var_guardar` caíram para ~500 mil (essencialmente só `$_` por linha), e o tempo de filtro caiu de ~16 ms/50 mil linhas para ~9 ms/50 mil linhas antes do dataset maior.

## Fast paths literais (item 32)

- Padrões sem metacaracteres em match (`=~`), `split` e `s///` usam `strstr` da glibc em vez de `regexec`; leitura em blocos já usa `memchr` para achar o fim da linha.
- `lc`/`uc` ASCII foram inlineados sem chamadas de locale.
- No dataset de 500 mil linhas, filtrar `ERROR` caiu de ~67 ms para ~43 ms.

## Riscos do paralelismo (`-j`)

Revisão aplicada ao modo `-j`:

- **Ordem/determinismo:** cada trabalhador escreve em um arquivo temporário próprio (`mkstemp`); o pai espera todos e concatena na ordem dos jobs. Não há escrita concorrente no stdout final.
- **`@ARGV`:** o pai mantém a lista original; workers recebem apenas segmentos/chunks. `@ARGV` não é apagado pelo pai.
- **Fallback sequencial:** se a AST do programa contém `state`, leitura interna com `<>`, `exit`, variáveis `$1`…`$9` (inclusive interpoladas em strings), `$a`/`$b` ou `@ARGV`, o modo paralelo recua para sequencial para preservar semântica (estado entre linhas, fonte de entrada única, término imediato do processo e capturas/globais que atravessam linhas).
- **Erros:** um erro em um trabalhador faz o pai sair com o primeiro status não-zero encontrado e concatena a saída só até esse chunk (inclusive a saída parcial dele); mensagens de stderr podem intercalar entre trabalhadores. A análise de segurança também varre o comparador **e** a lista do `sort` (capturas ali também forçam sequencial).
- **Recursos:** teto de 64 trabalhadores; arquivos temporários usam disco em `/tmp` e são removidos ao concatenar. Falha ao criar trabalhador é erro fatal.
- **Espera robusta:** `waitpid` repete em `EINTR`.

Limitação assumida: em modo paralelo, `state` nunca é compartilhado entre chunks justamente porque esses programas recuam para sequencial.

## Escalabilidade interna (item 42)

- Linha/coluna de token agora usa cache incremental (não varre a fonte inteira por token).
- Hashes ganharam índice por buckets hash mantendo a ordem de inserção em `itens` para `keys`/`values`.
- Arrays (`AV`) passaram a ter capacidade amortizada (`cap`) em `av_push`/`unshift`.
- Escopos de variáveis ganharam índice hash por escopo (`baldes`) e vetor de variáveis com capacidade amortizada.
- Falhas de alocação usam `xmalloc`/`xrealloc`/`xstrdup` com erro explícito; parser e chamadas têm limite de profundidade (512) com erro, em vez de estouro de pilha.

## Próximos gargalos prováveis

- `regexec` da libc (padrões reais por linha);
- alocações por linha (`sv_new_pv`, campos de `split`);
- busca linear de variáveis em escopos (ainda não é tabela hash);
- push/pop de escopo por bloco/iteração.
