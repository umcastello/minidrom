# Testes diferenciais contra o Perl 5

Estes casos cobrem comportamentos que o minidrom **promete preservar** em relação ao Perl e, por isso, comparam stdout e status de saída entre `./minidrom` e `perl -Mfeature=say`.

## Comportamentos preservados (devem continuar iguais)

- coerção não destrutiva (`"001" + 1` preserva a string original);
- cópia de valores, arrays e hashes na atribuição;
- isolamento de escopo de subrotina em relação aos locais da chamadora;
- precedência de `and`/`or` menor que a atribuição e de `&&`/`||` maior;
- `defined`, `exists`, `//` e contexto booleano de `undef` sem avisos espúrios;
- listas ordenadas, `keys`/`sort`, capturas de regex e substituição `s///`.
- combinações de operadores (`and`/`or` vs. atribuição, `&&`/`||`, ternário, comparações, `cmp`/`<=>`, `length`, `substr`, `index`/`rindex`);
- efeitos colaterais simples via subrotinas e mutação de coleções locais (`push`/`pop`/`shift`/`unshift`);
- erros: o runner também compara arquivos em `errors/`, exigindo status não-zero nos dois e o mesmo stdout parcial (o texto do erro é localizado e específico de cada interpretador);
- avisos: arquivos em `warnings/` exigem stdout igual e aviso presente nos dois (minidrom: `Aviso na linha …`; Perl: warning equivalente em inglês), sem comparar o texto exato.

## Divergências deliberadas (fora desta suíte)

- **Forma booleana impressa:** o Perl imprime vazio para falso; o minidrom imprime `0`/`1` de forma consistente nos testes atuais.
- **Contexto escalar de arrays:** no Perl, `@a` em contexto escalar vira contagem; no minidrom, um escalar que recebe um array guarda o array (stringificado por espaços). Use `$#a + 1` para contar.
- **Contexto escalar de listas:** no Perl, `(1, 2, 3)` em contexto escalar vale o último elemento; no minidrom, vale a lista stringificada.
- **Ordem de hashes sem `sort`:** o Perl não garante ordem; o minidrom preserva a ordem de inserção. Código portável deve usar `sort keys %h` quando a ordem importar.
- **Escopo léxico:** o minidrom usa uma aproximação em runtime (arquivo + locais próprios); não é uma análise léxica em tempo de compilação como a do Perl.
- **Regex:** subconjunto POSIX com a forma antiga `/padrao/ =~ $alvo` aceita por compatibilidade, além da forma Perl `$alvo =~ /padrao/`.
- **Paralelismo `-j`:** só é equivalente para programas independentes por linha/chunk; os demais casos recuam para sequencial.
- **Range com operandos string:** o Perl faz range mágico de strings preservando largura (ex.: `"001" .. "003"`); o minidrom faz range numérico, embora preserve as variáveis-limite originais.

Ao adicionar um caso aqui, ele deve passar nos dois interpretadores. Se um comportamento for divergente de propósito, documente-o acima em vez de forçar o caso nesta suíte.
