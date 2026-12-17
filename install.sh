#!/bin/sh
# Instalador do binário pré-compilado do minidrom (Linux).
# Uso:
#   curl -fsSL https://raw.githubusercontent.com/umcastello/minidrom/main/install.sh | sh
#   PREFIX="$HOME/.local" ./install.sh
#   MINIDROM_VERSION=0.2.0 ./install.sh
set -eu

REPO_OWNER=${MINIDROM_OWNER:-umcastello}
REPO_NAME=${MINIDROM_REPO:-minidrom}
PREFIX=${PREFIX:-"$HOME/.local"}
VERSION=${MINIDROM_VERSION:-}

arch=$(uname -m)
case "$arch" in
    x86_64|amd64) asset_arch=x86_64 ;;
    aarch64|arm64) asset_arch=aarch64 ;;
    *)
        echo "minidrom: arquitetura não suportada para binário pré-compilado: $arch" >&2
        echo "Compile a partir do código-fonte com: make && sudo make install" >&2
        exit 1
        ;;
esac

asset="minidrom-linux-$asset_arch"
if [ -n "$VERSION" ]; then
    case "$VERSION" in
        v*) tag=$VERSION ;;
        *) tag="v$VERSION" ;;
    esac
    base_url="https://github.com/$REPO_OWNER/$REPO_NAME/releases/download/$tag"
else
    base_url="https://github.com/$REPO_OWNER/$REPO_NAME/releases/latest/download"
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM

download() {
    url=$1
    dest=$2
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL "$url" -o "$dest"
    elif command -v wget >/dev/null 2>&1; then
        wget -qO "$dest" "$url"
    else
        echo "minidrom: instale curl ou wget para usar este instalador" >&2
        exit 1
    fi
}

download "$base_url/$asset" "$tmp/minidrom"
download "$base_url/$asset.sha256" "$tmp/$asset.sha256"

if command -v sha256sum >/dev/null 2>&1; then
    expected=$(awk '{ print $1 }' "$tmp/$asset.sha256")
    actual=$(sha256sum "$tmp/minidrom" | awk '{ print $1 }')
    if [ "$expected" != "$actual" ]; then
        echo "minidrom: checksum não confere para $asset" >&2
        exit 1
    fi
fi

chmod +x "$tmp/minidrom"
mkdir -p "$PREFIX/bin"
mv "$tmp/minidrom" "$PREFIX/bin/minidrom"

echo "minidrom instalado em $PREFIX/bin/minidrom"
case ":$PATH:" in
    *":$PREFIX/bin:"*) ;;
    *)
        echo "Dica: adicione $PREFIX/bin ao seu PATH, por exemplo:"
        echo "  export PATH=\"$PREFIX/bin:\$PATH\""
        ;;
esac
