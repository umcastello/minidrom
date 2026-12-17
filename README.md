# NAME

minidrom - interpretador minimalista de um subconjunto de Perl

# SYNOPSIS

**minidrom** \[_opção_\] \[_arquivo_\]

**minidrom** **-c** \[_arquivo_\]

**minidrom** **-e** _código_

**minidrom** **-h**|**--help**

**minidrom** **-v**|**--version**

# DESCRIPTION

**minidrom** é um micro-interpretador, escrito em C, de um subconjunto moderno de Perl para scripts pequenos e pipelines de texto. Ele compila para um único binário pequeno, sem dependências além da biblioteca C e de regex POSIX, e foi pensado para ser leve, portátil, auditável e fácil de aprender.

Projeto experimental/educacional, distribuído sob a GNU GPLv3. O objetivo é implementar recursos modernos de forma incremental e deixar de fora recursos antigos, ambíguos ou problemáticos (por exemplo, `goto`). O minidrom não pretende substituir o Perl completo nem vencer `sed`, `awk` ou `grep` em throughput geral: sua proposta é escrever filtros de texto legíveis e previsíveis sem carregar a linguagem inteira.

Sem arquivo, o minidrom lê o código da entrada padrão. Quando a entrada padrão é um terminal interativo, ele exibe um banner com versão, data de build, compilador e plataforma. Em pipe ou redirecionamento, nenhum banner é exibido.

A linha shebang é ignorada quando termina em `/perl`, `/minidrom`, ` perl` ou ` minidrom`, como em `#!/usr/bin/env minidrom`. As diretivas `use strict;` e `use warnings;` são aceitas e ignoradas, pois já são o padrão do minidrom. Variáveis devem ser declaradas com `my` ou `state` antes do uso.

# INSTALL

A partir do código-fonte:

    make
    make test
    sudo make install

Para instalar em outro prefixo (por exemplo, na sua pasta pessoal):

    make install PREFIX="$HOME/.local"

Para remover:

    sudo make uninstall

O build padrão com `make` é portátil (apenas `-O2 -g`, sem instruções específicas da CPU atual) e é o recomendado para distribuição. Otimizações específicas são opcionais e não fazem parte do build padrão:

    make OPT_NATIVE=1   # usa -march=native; binário só para arquitetura/família de CPU parecida
    make OPT_LTO=1      # usa -flto

PGO não é usado por padrão; se for adotado no futuro, continuará opcional e documentado.

Tarball de release:

    tar xzf minidrom-0.2.0.tar.gz
    cd minidrom-0.2.0
    make
    make test
    sudo make install

# OPTIONS

- **-c**

    Verifica a sintaxe do programa e sai, sem executá-lo. Pode ser combinado com `-e`.

- **-e** _código_

    Executa código inline. Múltiplas opções `-e` são concatenadas por linha. Não pode ser combinada com um arquivo.

- **-n**

    Envolve o programa num loop implícito de leitura de linhas (arquivos de `@ARGV` ou stdin), definindo `$_` a cada iteração.

- **-p**

    Como **-n**, mas imprime `$_` ao final de cada iteração.

- **-j** _N_

    Executa os modos **-n**/**-p** com _N_ trabalhadores em paralelo (via fork sobre arquivos ou chunks; padrão: 1, máximo: 64). A ordem da saída é preservada. O modo paralelo só é usado para programas independentes por linha/chunk: se o programa usa `state`, leitura interna com `<>`, `exit`, capturas `$1`…`$9`, `$a`/`$b` ou `@ARGV`, o minidrom recua automaticamente para execução sequencial para preservar a semântica

- **-h**, **--help**

    Mostra a ajuda e sai.

- **-v**, **--version**

    Mostra a versão e sai.

# ERROS

Erros de sintaxe e de execução são escritos na saída de erro e incluem linha e coluna, por exemplo:

    Erro na linha 3, coluna 5: variável '$nope' não declarada

Avisos também incluem linha e coluna, por exemplo quando uma string não numérica é usada em operação aritmética:

    Aviso na linha 5, coluna 18: argumento "abc" não é numérico em operação '+'

# CONTEXTO

O minidrom simplifica os contextos do Perl. Em contexto void (statement), o resultado é descartado. Em contexto de lista — lado direito de `@array`/`%hash`, argumentos, `foreach`, `grep`, `map`, `split` e afins — valores são tratados como listas. Em contexto escalar, porém, o valor é mantido como está: atribuir um array a um escalar guarda o array (que é stringificado como os elementos separados por espaço), e não o número de elementos como no Perl; para contar elementos, use `$#array + 1`. Da mesma forma, atribuir uma lista literal a um escalar guarda a lista, não apenas o último elemento. Operadores impõem contexto numérico ou de string aos operandos, com coerção; usar `undef` em contexto numérico ou de string gera aviso com linha/coluna, mas usar em contexto booleano ou com `defined`/`//` não gera aviso por esse uso. Leituras numéricas comuns não destroem a representação em string do original (por exemplo, `"001" + 1` não muda a variável), e atribuições copiam arrays/hashes em vez de compartilhá-los. O escopo segue uma aproximação léxica em tempo de execução: uma subrotina enxerga o escopo de arquivo e seus próprios locais, mas não os locais da chamadora; blocos soltos criam escopo. A precedência segue o Perl nos pontos relevantes: `&&`/`||` ligam mais forte que a atribuição, enquanto `and`/`or` ligam mais fraco (por exemplo, `$x = 1 and 0` atribui `1` a `$x`).

# FEATURES

- Variáveis escalares, arrays e hashes (`my $x`, `my @a = (...)`, `my %h = ("k", "v", ...)`), com ou sem inicializador
- Fat comma `=` como separador de lista; bareword à esquerda vira string
- Builtins iniciais: `keys %h`, `values %h`, `sort` padrão (strings) e `sort` com bloco comparador (`$a <=` $b>, `$a cmp $b`), `length`, `exists`, `chomp`, `lc`, `uc`, `split`, `join`, `substr`, `index`/`rindex`, `push`, `pop`, `shift`, `unshift` e `reverse`
- Atribuição e acesso por índice/chave (`$a[0]`, `$h{"chave"}`)
- Aritmética, comparação, concatenação (`.`) e negação lógica (`!`), com literais inteiros e decimais
- Incremento e decremento escalar (`$x++`, `++$x`, `$x--`, `--$x`)
- Aviso para string não numérica em operação aritmética
- Operadores lógicos `&&`, `||`, `and`, `or` (com curto-circuito) e ternário `?:`
- Comparações de string `eq`, `ne`, `lt`, `le`, `gt`, `ge` e operador `defined`
- Valor `undef` e operador `//` (defined-or, com curto-circuito)
- Operador range `..` e último índice de array `$#array`
- Variável escalar persistente `state $x = ...` (inicialização única por declaração)
- Controle de fluxo: `if` / `elsif` / `else` / `unless` / `while` / `for` / `foreach`, com `last`/`next` e formas postfix (`... if`, `... unless`, `... while`, `... for`)
- Subrotinas com `sub`, argumentos em `@_` e `return`
- `print` (sem quebra de linha)
- `say` (com quebra de linha)
- Regex simples no estilo Perl: `$alvo =~ /padrao/` e `$alvo !~ /padrao/` (regex POSIX), com capturas `$1`…`$9` e substituição `s///` (flags `g` e `i`); a forma antiga `/padrao/ =~ $alvo` segue aceita por compatibilidade
- `grep` e `map`
- Comentários com `#`
- Escapes em strings: `\n`, `\t`, `\"`, `\\`, `\$`
- Strings literais com aspas simples `'...'`, sem interpolação (só `\'` e `\\` escapam)
- Interpolação de variáveis escalares em strings: `"x = $x"`; também `$a[$i]` e `$h{$k}`
- Shebang `/perl`, `/minidrom` e `#!/usr/bin/env perl` ignorados
- `use strict;` e `use warnings;` aceitos e ignorados (já são o padrão); variáveis exigem declaração prévia
- Mensagens de erro com linha e coluna
- Ferramentas de shell: `@ARGV`, `exit` com código de saída, leitura de linhas com `<>`/<STDIN> definindo `$_` e modos de filtro `-n`/`-p`

# LIMITATIONS

O minidrom implementa apenas um subconjunto deliberado de Perl. Entre as limitações atuais estão: sem referências, pacotes/módulos, orientação a objetos, Unicode ou ecossistema CPAN; regex POSIX simples; contexto escalar/lista simplificado; `state` apenas para escalares; e nenhuma pretensão de superar `grep`, `awk` ou `sed` em velocidade bruta.

# EXAMPLES

Compilar:

    make

Testar:

    make test

Executar um programa:

    ./minidrom arquivo.dr

Executar código inline:

    ./minidrom -e 'say "Ola";'

Validar sintaxe de código inline:

    ./minidrom -c -e 'say "Ola";'

Ler da entrada padrão:

    echo 'say "Ola";' | ./minidrom

Exemplo de programa:

    my $a = 15;
    my $b = 27;
    say("Soma = " . ($a + $b));

Saída:

    Soma = 42

Declarações sem inicializador:

    my $nome;
    my @itens;
    my %dados;
    say($nome // "vazio");

Saída:

    vazio

Interpolação e literais decimais:

    my $celsius = 33;
    my $kelvin = $celsius + 273.15;
    say("$celsius C equivalem a $kelvin K");

Saída:

    33 C equivalem a 306.15 K

Defined-or:

    my $nome = undef;
    say($nome // "anonimo");
    say(0 // "nao zero");

Saída:

    anonimo
    0

Lógicos e ternário:

    say(0 || "padrao");
    say(1 ? "sim" : "nao");

Saída:

    padrao
    sim

Comparação de strings e defined:

    my $nome;
    say("ana" lt "bia");
    say(defined $nome);

Saída:

    1
    0

Variável persistente:

    sub contador {
        state $n = 0;
        $n++;
        return $n;
    }
    say(contador());
    say(contador());

Saída:

    1
    2

Loops:

    for (my $i = 0; $i < 3; $i++) {
        say($i);
    }
    foreach my $n (10, 20) {
        say($n);
    }

Saída:

    0
    1
    2
    10
    20

Relatório ordenado:

    my %idades = (Ana => 25, Bruno => 30, Carla => 22);
    foreach my $pessoa (sort keys %idades) {
        say("$pessoa: $idades{$pessoa}");
    }

Saída:

    Ana: 25
    Bruno: 30
    Carla: 22

Filtro de linhas (arquivos passados como argumentos ou stdin):

    while (<>) {
        chomp;
        say("linha: $_");
    }

# RECIPES

Contar linhas de um arquivo:

    minidrom -e 'my $n = 0; while (<>) { $n++; } say($n);' arquivo.txt

Filtrar um log:

    minidrom -e 'while (<>) { print($_) if ($_ =~ /ERROR/); }' app.log

Extrair o terceiro campo de cada linha:

    minidrom -e 'while (<>) { chomp; my @f = split /\s+/, $_; say($f[2]); }' arquivo.txt

Somar uma coluna numérica:

    minidrom -e 'my $s = 0; while (<>) { chomp; my @f = split /\s+/, $_; $s = $s + $f[4]; } say($s);' arquivo.txt

Com os modos de filtro:

    minidrom -n -e 'chomp; say($_);' < arquivo.txt
    minidrom -p -e '$_ = uc($_);' < arquivo.txt

Benchmarks reproduzíveis estão em `benchmark/run_benchmarks.sh`; os resultados mais recentes ficam em `benchmark/results.md`.

# BENCHMARKS

Não prometemos que o minidrom seja mais rápido que `grep`, `awk`, `sed` ou Perl 5 em throughput geral. As vantagens que afirmamos são apenas as medidas em `benchmark/results.md` no ambiente registrado: startup baixo, binário pequeno, baixo uso de memória em tarefas simples e, para tarefas grandes paralelizáveis com `-j`, ganho multicore comprovado nas tarefas medidas.

# AUTHOR

Ulisses Manzo Castello

# LICENSE

Este projeto é distribuído sob a licença GNU GPLv3.
A GPLv3 garante que o código e os trabalhos derivados continuem livres sob a mesma licença quando distribuídos.

Veja o arquivo LICENSE para o texto completo.
