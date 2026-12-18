# Tutorial copy/paste — minidrom

Um tutorial curto e executável: copie cada bloco `sh` e cole no seu terminal, um de cada vez.
Os blocos sem linguagem (`text`) são só a saída esperada — não cole na shell.

<p align="left"><img src="minidromedario2.jpeg" alt="Minidrom, um filhote de dromedário humanizado com óculos e boné, trabalhando com strings" width="180"></p>

## 0. Instale e confira

Linux x86_64/aarch64, binário pré-compilado:

```sh
curl -fsSL https://raw.githubusercontent.com/umcastello/minidrom/main/install.sh | sh
export PATH="$HOME/.local/bin:$PATH"
minidrom --version
```

Saída esperada:

```text
minidrom 0.2.2
```

Sem binário pré-compilado, compile do fonte:

```sh
git clone https://github.com/umcastello/minidrom.git
cd minidrom
make
make test
sudo make install
```

Trabalhe numa pasta vazia de exemplos:

```sh
mkdir -p ~/minidrom-tutorial
cd ~/minidrom-tutorial
```

---

## 1. Crie um arquivo de texto

```sh
cat <<'EOF' > file01.txt
you
you
I
me
you and you
EOF
```

Confira o conteúdo:

```sh
cat file01.txt
```

Saída esperada:

```text
you
you
I
me
you and you
```

---

## 2. Mostre as linhas, uma por uma

Com o modo `-p`, o programa roda para cada linha e imprime `$_` no final da iteração:

```sh
minidrom -p -e '' file01.txt
```

Saída: o mesmo conteúdo de `file01.txt`.

Equivalente, sem `-p`:

```sh
minidrom -e 'while (<>) { print($_); }' file01.txt
```

---

## 3. Procure-troque: primeira ocorrência por linha

```sh
minidrom -p -e 's/you/we/;' file01.txt
```

Saída esperada:

```text
we
we
I
me
we and you
```

Repare: só a primeira ocorrência de cada linha foi trocada.

---

## 4. Procure-troque: todas as ocorrências por linha

Use a flag `g`:

```sh
minidrom -p -e 's/you/we/g;' file01.txt
```

Saída esperada:

```text
we
we
I
me
we and we
```

> Isso imprime na **tela** (stdout). A entrada continua vindo do arquivo-normal via `<>`.

---

## 5. Grave o resultado de volta no arquivo

Nunca redirecione direto para o mesmo arquivo de entrada — a shell truncaria o arquivo antes de o minidrom lê-lo. Use um temporário:

```sh
minidrom -p -e 's/you/we/g;' file01.txt > file01.txt.tmp
mv file01.txt.tmp file01.txt
cat file01.txt
```

---

## 6. Filtre um log

Crie um log pequeno:

```sh
cat <<'EOF' > app.log
2026-01-01T00:00:00 ERROR api GET 10 user0
2026-01-01T00:00:20 INFO web POST 20 user1
2026-01-01T00:00:40 ERROR worker PUT 30 user2
EOF
```

Filtre as linhas de erro:

```sh
minidrom -n -e 'print($_) if ($_ =~ /ERROR/);' app.log
```

Saída esperada:

```text
2026-01-01T00:00:00 ERROR api GET 10 user0
2026-01-01T00:00:40 ERROR worker PUT 30 user2
```

O mesmo filtro, em paralelo, para arquivos grandes:

```sh
minidrom -j4 -n -e 'print($_) if ($_ =~ /ERROR/);' app.log
```

---

## 7. Extraia um campo e some uma coluna

Extrair o terceiro campo (serviço) de cada linha:

```sh
minidrom -e 'while (<>) { chomp; my @f = split /\s+/, $_; say($f[2]); }' app.log
```

Saída esperada:

```text
api
web
worker
```

Somar a quinta coluna (número):

```sh
minidrom -e 'my $s = 0; while (<>) { chomp; my @f = split /\s+/, $_; $s = $s + $f[4]; } say($s);' app.log
```

Saída esperada:

```text
60
```

---

## 8. Rode como script executável

Crie um script com shebang:

```sh
cat <<'EOF' > ola.dr
#!/usr/bin/env minidrom
say("Ola do Minidrom");
EOF
chmod +x ola.dr
./ola.dr
```

Saída esperada:

```text
Ola do Minidrom
```

---

## Próximos passos

- Rode `minidrom -h` para ver as opções.
- Veja as receitas em `README.md` e os benchmarks em `benchmark/`.
- Para outros exemplos, navegue pelos arquivos `*.dr` do repositório.
