#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
make -s all
BIN=./build/grafos
# Tamanhos maiores podem ser informados explicitamente como argumentos.
# Evita alocar a matriz ponderada do dataset completo (~9 GB) por padrão.
if [ "$#" -eq 0 ]; then set -- 100 500 1000; fi
for repr in lista matriz; do
    for n in "$@"; do
        echo "== repr=$repr N=$n"
        "$BIN" --repr=$repr --limit=$n || { echo "falhou em N=$n"; exit 1; }
    done
done
