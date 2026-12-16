#!/bin/sh
# Builds fastchess and fetches Stockfish's balanced 8-move opening book into
# .tools/ (git-ignored), for scripts/selfplay.sh.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .tools/books
[ -d .tools/fastchess-src ] || git clone --depth 1 https://github.com/Disservin/fastchess.git .tools/fastchess-src
make -C .tools/fastchess-src -j8
if [ ! -f .tools/books/8moves_v3.pgn ]; then
    curl -sSL -o .tools/books/8moves_v3.pgn.zip https://github.com/official-stockfish/books/raw/master/8moves_v3.pgn.zip
    unzip -o -q .tools/books/8moves_v3.pgn.zip -d .tools/books
fi
