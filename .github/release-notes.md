## Destaques

<!-- Resumo em 2–4 frases do que esta versão adiciona/corrige. Sem promessas de velocidade não medidas. -->

## Instalação

Linux x86_64/aarch64 (binário pré-compilado):

```sh
curl -fsSL https://raw.githubusercontent.com/umcastello/minidrom/main/install.sh | sh
```

Ou a partir do código-fonte:

```sh
tar xzf minidrom-<versao>.tar.gz
cd minidrom-<versao>
make
make test
sudo make install
```

## Verificação

```sh
sha256sum -c minidrom-<versao>.tar.gz.sha256
minidrom --version
```

## Limitações conhecidas

<!-- Liste apenas limitações verificadas e já documentadas no README/POD. -->
