#!/bin/sh
# Plays the current build against a saved one and reports the Elo difference.
#
#   scripts/selfplay.sh OLD [GAMES]
#
# OLD is a build saved with `make save NAME=OLD`. GAMES (default 200) is
# rounded up to an even number: every opening is played twice, once with each
# side as White. Games are 10+0, the tournament's 1+0 sped up, so time
# management is tested too. The games go to build/selfplay.pgn, replacing the
# last match's, and fastchess keeps its match state in build/selfplay-state.json.
#
# Needs .tools/fastchess-src/fastchess and .tools/books/8moves_v3.pgn; see
# scripts/setup-selfplay.sh.
set -eu
cd "$(dirname "$0")/.."

old=${1:?usage: scripts/selfplay.sh OLD [GAMES]}
games=${2:-200}
fastchess=.tools/fastchess-src/fastchess
book=.tools/books/8moves_v3.pgn

[ -x "$fastchess" ] && [ -f "$book" ] || { echo "run scripts/setup-selfplay.sh first" >&2; exit 1; }
[ -x "builds/$old" ] || { echo "no build builds/$old; save one with: make save NAME=$old" >&2; exit 1; }
make native

exec "$fastchess" \
    -engine cmd=build/bot-native name=new \
    -engine cmd="builds/$old" name="$old" \
    -each proto=uci tc=10+0 \
    -openings file="$book" format=pgn order=random \
    -rounds $(( (games + 1) / 2 )) -repeat \
    -concurrency 6 \
    -pgnout file=build/selfplay.pgn append=false \
    -config outname=build/selfplay-state.json
