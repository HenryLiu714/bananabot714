# bananabot714: constraints

The rules this engine must follow. Sources: `~/Chess-Tournament-2026`,
mainly `docs/building-your-bot.md`, `src/tourney/limits.py`,
`src/tourney/sandbox.py` and `src/tourney/botconfig.py` (the lichess-bot
config). If these notes and the code disagree, the code is right.

Our choices: **C++**, **UCI**.

## The binary

- **One file**: a statically linked Linux x86-64 ELF, 64-bit. Both "statically
  linked" and "static-pie linked" pass. The upload check rejects any binary
  with a `PT_INTERP` header (dynamic linking).
- **At most 1 MiB (1,048,576 bytes).** The design spec says "1 MB", but
  `limits.py` sets `MAX_BINARY_BYTES = 1_048_576`.
- **Everything goes inside the binary**: opening book, eval weights or NNUE,
  any tables. The engine can't read any other file.
- **Build** (from the guide): `zig c++ -target x86_64-linux-musl -O2 -static -s -o bot *.cpp`
  - Keep `-s`. Without it, a tiny `<iostream>` bot is about 6.8 MB. With it,
    about 470 KB, and most of that is `<iostream>`. **Use `<cstdio>`**
    (`fgets`/`printf`/`fflush`) and skip iostreams to save space for
    embedded data.
- **Check before uploading:**
  - `file bot` must show `x86-64` plus `statically linked` or
    `static-pie linked`.
  - `ls -l bot` must show at most 1048576 bytes.
- **Target CPU**: the server has an AMD Athlon Silver 3050U. Build for plain
  x86-64 by default. Never use `-march=native`. Before adding `-mpopcnt`,
  `-mbmi2`, `-mavx2` or similar, check `/proc/cpuinfo` on the server. A
  missing instruction kills the bot with SIGILL. Also, PEXT is very slow on
  AMD CPUs older than Zen 3, so use magic bitboards rather than PEXT.

## The sandbox (every game, and the upload check)

- **128 MB of memory in total**, no swap. That covers code, stack, heap and
  hash. Going over means SIGKILL (exit 137). The limit "may be tightened later
  (e.g. 64 MB)", so **keep the default hash at 64 MB or less**. 16–32 MB
  leaves the most headroom.
- **1 CPU.** Extra threads gain nothing, so **search single-threaded**. Max
  64 processes or threads.
- **No network.** The filesystem is read-only, and the image is `FROM scratch`
  (no libc, no shell). The only writable place is `/tmp`: 16 MB, in RAM
  (counts toward memory), `noexec`, empty every game.
- Runs as uid/gid 65534 with all capabilities dropped, under gVisor (`runsc`).
- **A fresh process for every game**, started as `/engine` with no arguments.
  Nothing carries over between games, so no learning files.
- **Never exit with code 125** (Docker's own failure code; it makes the
  check report "sandbox unavailable").

## UCI behaviour

- **Flush stdout after every line.** Otherwise the bridge never sees our
  output.
- **No `setoption` is ever sent** for Hash, Threads or our own options. Our
  defaults are what plays. python-chess may set `Ponder`, `MultiPV`,
  `UCI_AnalyseMode`, `UCI_Chess960`, `UCI_Variant` and `UCI_Opponent` if we
  declare them, so either don't declare them or accept them without breaking.
- **The upload check** (fails the upload if any step misses):
  1. `uci` must get `uciok` within **5 s of container start**. Answer
     `uciok` right away, then do heavy init (table generation, unpacking
     weights) before `readyok`.
  2. `isready` must get `readyok` within **5 s**.
  3. `position startpos` then `go wtime 60000 btime 60000 winc 0 binc 0` must
     get a **legal** `bestmove` within **10 s**.
  4. `quit`.
  - The check **does not send `ucinewgame`**, so the engine must work without
    it.
- **In a game**, the bridge sends:
  - `uci`, `ucinewgame`, `isready`, then per move
    `position startpos moves ...` (always the full move list, which gets long
    late in the game) and `go ...`.
  - **Our first move comes with `go movetime 10000`** (the clock hasn't
    started yet). Every later move comes with
    `go wtime W btime B winc 0 binc 0`. **Handle both.**
  - No `go ponder`, ever. `quit` at the end.
- Moves are in UCI notation: `e2e4`, castling as king move `e1g1`, promotion
  `e7e8q`.
- **Always print a real move.** A bare `bestmove` or `bestmove 0000` is
  rejected as illegal. Anything on stderr, and `info` lines on stdout, are
  fine.

## Games and time

- **1+0 bullet**: 60 s for the whole game, no increment. Flagging loses.
- **Our clock is reported short.** lichess-bot takes `move_overhead: 1000` ms
  (1 s) plus the time it has already spent off `wtime`/`btime`. Don't add a
  big safety margin on top; a small one for our own output and process
  overhead is enough.
- Time management must budget for about 60 s across the whole game, with no
  increment to fall back on. Have a "low time, move fast" mode.
- **A crash or OOM mid-game**: the bridge restarts a fresh process from the
  current position, and the restart time comes off our clock. Repeated crashes
  lose on time.
- **An illegal move mid-game** means the bridge resigns for us. With fewer
  than two moves played, the game is aborted and counted as failed.
- **No outside help**: lichess-bot's polyglot book, cloud eval, opening
  explorer, online and local tablebases, and auto resign/draw are all off.
  The engine never resigns or offers draws through the bridge.
- **A match** is 6 casual games against one opponent's current version. Our
  new version is White in games 1, 3 and 5. Standings count matches won
  (½ for a drawn match), with game points breaking ties. Only our current
  version's matches count.
- The **test bot** (`supereviltestingbot`) plays random legal moves. We should
  beat it almost every game. Losing to it means a bug.

## Testing locally before upload

The guide's section 5 runs the same sandbox through Docker Desktop (no gVisor,
Rosetta emulation on Apple silicon, so don't use it for timing):

```sh
# Dockerfile:  FROM scratch / COPY bot /engine
docker build --platform linux/amd64 -t bot-test .
(printf 'uci\nisready\nposition startpos\ngo wtime 60000 btime 60000 winc 0 binc 0\n'; sleep 10; printf 'quit\n') \
  | docker run -i --rm --pull never --network none --read-only --cpus 1 --cpu-shares 4096 \
      --memory 128m --memory-swap 128m --pids-limit 64 --user 65534:65534 --cap-drop ALL \
      --security-opt no-new-privileges --tmpfs /tmp:size=16m,noexec --log-driver none \
      --platform linux/amd64 bot-test /engine; echo "exit code $?"
```

Expect `uciok`, `readyok`, a legal `bestmove`, then `exit code 0`. This test
can't catch an ARM build; the `file` check does.

## Design consequences

- Single-threaded search; small default hash (16–32 MB) with no reliance on a
  `Hash` option being set.
- Stay well under 1 MiB: `<cstdio>`, `-s`, maybe
  `-ffunction-sections -fdata-sections -Wl,--gc-sections`. Any book or net
  must fit inside the remaining space.
- A fast `uci` reply; init before `readyok`; lazy-init if `ucinewgame` never
  comes.
- Time management for `movetime` and for `wtime`/`btime` with zero increment.
- Robust `position ... moves` parsing for long move lists; a reliable legal
  move generator (perft-tested), since one illegal move loses the game.
- Never crash. Crashes cost clock time; OOM is SIGKILL.

## Open items

- Confirm the 3050U's instruction set (`/proc/cpuinfo`: popcnt, bmi1/bmi2,
  avx2) before choosing `-m` flags.
- The memory limit may drop to 64 MB. Pick the hash default with that in mind.
