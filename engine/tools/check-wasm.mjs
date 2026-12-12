import assert from "node:assert/strict";
import { solve } from "../../dist/solve.mjs";
import { buildPuzzle } from "../../src/core/build.js";
import { makePuzzleFile } from "../../src/core/exporter.js";
import * as p from "../../src/core/presets.js";

const presets = [
  ...[2, 3, 4].map(n => ["cube" + n, p.cubeShape(), p.cubeCuts(n)]),
  ["skewb", p.cubeShape(), p.skewbCuts()],
  ["pyraminx", p.tetrahedronShape(), p.pyraminxCuts()],
  ["megaminx", p.dodecahedronShape(), p.dodecahedronCuts(0.75)],
];

let seed = 1729;
function random() {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  return seed / 2 ** 32;
}

for (const [name, shape, cuts] of presets) {
  const puzzle = makePuzzleFile(buildPuzzle(name, shape, cuts), "colors");
  delete puzzle.geometry;
  const goal = puzzle.solved;
  const current = goal.slice();
  const names = Object.keys(puzzle.moves);
  function turn(move, inverse) {
    const previous = current.slice();
    puzzle.moves[move].perm.forEach((j, i) => {
      current[inverse ? i : j] = previous[inverse ? j : i];
    });
  }
  for (let i = 0; i < 25; i++) {
    turn(names[Math.floor(random() * names.length)], random() < 0.5);
  }
  assert.notDeepEqual(current, goal);
  const result = await solve({ puzzle, current, goal });
  assert.equal(result.status, "solved", JSON.stringify(result));
  for (const token of result.moves) {
    const [, move, inverse, units] = /^([A-Za-z_]+)('?)(\d*)$/.exec(token);
    for (let i = 0; i < Number(units || 1); i++) turn(move, Boolean(inverse));
  }
  assert.deepEqual(current, goal);
  console.log(name, result.length, "moves verified");
}
