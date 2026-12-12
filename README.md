# Twisty Puzzle Builder and Solver

[Open the live puzzle solver](https://adarshraj556.github.io/twisty-puzzle-solver/)

A general toolchain for twisty puzzles. Build any convex shape in the browser, cut it into pieces, paint a start and goal state, and a C++ engine tells you whether it is solvable, impossible or invalid, then finds a solution that the viewer animates.

The engine is shape-blind. It never sees geometry, only slots, tokens and permutations, so the same code solves a 2x2, a Skewb, a Megaminx or a puzzle you invented.

## How it works

1. **Builder (JavaScript).** Convex shapes are clipped by planes into pieces. A turn is legal only if every corner of the turning layer lands on a corner. The result is exported as JSON: slots, tokens, moves as permutations, and the start and goal painting.
2. **Engine (C++17, no dependencies).** Reads that JSON and works only with permutations.
3. **Viewer (three.js + Vite).** Draws the puzzle, sends it to the engine and plays the solution back with step, scrub and speed controls. If a state is impossible, the blocking slots flash.

## What the engine does

- **Exact solvability check** with a stabilizer chain (deterministic Schreier-Sims). Impossible states are proven impossible and the blocking slots are reported.
- **Repeated colours** are resolved by reading stickers as pieces and trying every consistent reading.
- **Small puzzles** (up to about 3 billion states): bidirectional BFS, or IDA\* with pattern databases, giving provably shortest solutions.
- **Huge puzzles** (3x3, Megaminx, 7x7): short-word tables (Minkwitz style) and window shortening. Examples: 3x3 about 100 moves, Megaminx about 340.
- **Memory-safe.** Words are stored as small recipe nodes and expanded lazily. Searches have node and memory budgets, and every answer is re-applied to the real state before it is returned.

## Run it

Use Node 22.12 or newer, a C++17 compiler and CMake 3.16 or newer. The local engine runner uses Bash.

```bash
npm install
cmake -S engine -B engine/build
cmake --build engine/build
npm run dev
```

Open the printed address, pick a preset (2x2, 3x3, 4x4, Skewb, Pyraminx, Megaminx) or build your own, press **Scramble**, then **Solve**, then **Play**.

The dev server runs the engine through `engine/tools/run_capped.sh`, which limits it to 1000 MB and 60 seconds per solve.

## GitHub Pages

The live demo runs the C++ solver in a Web Worker using WebAssembly. Puzzles stay in the browser. Each solve has a 60-second timeout and a 1000 MiB WebAssembly memory limit. Resetting or editing the puzzle cancels the current solve.

Pushes to main run the JavaScript and native tests, compile the engine with Emscripten, and replay a solution for each playable preset before publishing the site.

To preview the complete site locally, install and activate Emscripten 4.0.10, then run these commands from the project root.

```bash
npm ci
npm run build:pages
node engine/tools/check-wasm.mjs
npx vite preview
```

Open the preview URL under `/twisty-puzzle-solver/`. The plain `npm run build` command only builds the frontend.

## Tests

```bash
npm test
./engine/build/engine_tests
```

The JS tests check the geometry and the exported file. The C++ tests (300+ checks) cross-check the chain, relabeler and every search method on small puzzles, and test the presets.

## Engine command line

```bash
./engine/build/engine info puzzle.json
./engine/build/engine solve puzzle.json request.json
```

## Layout

```
index.html, src/        builder and viewer
src/core/               geometry, pieces, moves, exporter, presets
vite.config.js          dev server and engine bridge
engine/src/             C++ engine
engine/tests/           engine tests and puzzle data
tests/                  JS tests
```

## Limits

- Puzzles with very many identical pieces (6x6 and larger, in colour mode) can be ambiguous to read and are refused.
- Very large puzzles get a solution, not a shortest one. The viewer labels each answer as shortest, shortened, or not shortest.
- A solve is capped at 60 seconds and 1 GB through the dev server.
