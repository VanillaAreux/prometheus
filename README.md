# Prometheus Chess Engine

Prometheus is an independent chess engine written in C++20. It speaks the Universal Chess Interface (UCI), so it can be used with compatible chess GUIs.

## Build

Requires CMake 3.16+ and a C++20 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The executable is `prometheus` (`prometheus.exe` on Windows).

## Run

```sh
./build/prometheus
```

Then send UCI commands:

```text
uci
isready
ucinewgame
position startpos
go depth 8
```

You can also load a FEN and move list:

```text
position fen rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1 moves e2e4 e7e5
go movetime 1000
```

Type `quit` to exit. `stop` stops the current search.

## Current capabilities

- Legal move generation, including castling, en passant and all four promotions
- Check, checkmate and stalemate detection
- Iterative-deepening negamax with alpha-beta pruning
- Quiescence search and a transposition table
- Basic material and positional evaluation
- UCI `position`, `go depth`, `go movetime`, `stop`, `ucinewgame`, and `quit`

## Project status

This is the first playable foundation, not a tournament-strength engine yet. Search strength, time management, repetition handling, draw rules, hash configuration, perft testing, and evaluation will be expanded in later versions. Run it against a trusted chess GUI and validate positions before relying on it for serious analysis.
