# Prometheus Chess Engine

An independent C++20 chess engine with UCI support and a browser frontend powered by the same engine compiled to WebAssembly.

## Engine
- Legal move generation, castling, en passant and promotions
- Iterative-deepening negamax, alpha-beta pruning, quiescence search and transposition table
- Positional evaluation and UCI depth/movetime controls

## Browser frontend
Play vs Prometheus, engine-vs-engine, or use the analysis board. The interface includes difficulty levels, legal-move highlights, promotion selection, move history, PGN copying, hints and board flipping. Engine search runs locally in WebAssembly.

GitHub Actions builds native Windows/Linux executables and a `prometheus-web` artifact with the static frontend plus the generated WebAssembly engine.

## Native build
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Web build
Install Emscripten, then:
```sh
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web --parallel
cp build-web/prometheus.js web/prometheus.js
cp build-web/prometheus.wasm web/prometheus.wasm
python -m http.server 8080 --directory web
```
Open http://localhost:8080. The chess rules library is loaded from jsDelivr; search runs locally. Higher search depths take longer, especially on phones.
