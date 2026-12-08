import test from "node:test";
import assert from "node:assert/strict";
import { buildPuzzle } from "../src/core/build.js";
import { makePuzzleFile } from "../src/core/exporter.js";
import { rotateAroundLine, samePoint } from "../src/core/vector.js";
import {
  cubeShape,
  cubeCuts,
  skewbCuts,
  tetrahedronShape,
  pyraminxCuts,
  dodecahedronShape,
  dodecahedronCuts,
} from "../src/core/presets.js";

function permutationOrder(perm) {
  let order = 1;
  const seen = [];
  for (let start = 0; start < perm.length; start++) {
    if (seen[start]) {
      continue;
    }
    let cycleLength = 0;
    let current = start;
    while (!seen[current]) {
      seen[current] = true;
      current = perm[current];
      cycleLength++;
    }
    order = leastCommonMultiple(order, cycleLength);
  }
  return order;
}

function greatestCommonDivisor(a, b) {
  if (b === 0) {
    return a;
  }
  return greatestCommonDivisor(b, a % b);
}

function leastCommonMultiple(a, b) {
  return (a * b) / greatestCommonDivisor(a, b);
}

function combine(first, second) {
  const result = [];
  for (let i = 0; i < first.length; i++) {
    result.push(second[first[i]]);
  }
  return result;
}

function countMoved(perm) {
  let count = 0;
  for (let i = 0; i < perm.length; i++) {
    if (perm[i] !== i) {
      count++;
    }
  }
  return count;
}

function isPermutation(perm) {
  const sorted = perm.slice().sort((a, b) => a - b);
  for (let i = 0; i < sorted.length; i++) {
    if (sorted[i] !== i) {
      return false;
    }
  }
  return true;
}

test("3x3x3 cube has 54 stickers and 9 moves", () => {
  const puzzle = buildPuzzle("cube 3", cubeShape(), cubeCuts(3));
  assert.equal(puzzle.pieces.length, 27);
  assert.equal(puzzle.stickers.length, 54);
  assert.equal(puzzle.faceCount, 6);
  assert.equal(puzzle.moves.length, 9);
  assert.equal(puzzle.rejected.length, 0);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 4);
    assert.ok(isPermutation(move.perm));
    assert.equal(permutationOrder(move.perm), 4);
  }
});

test("a face turn moves 20 stickers and a middle slice moves 12", () => {
  const puzzle = buildPuzzle("cube 3", cubeShape(), cubeCuts(3));
  for (const move of puzzle.moves) {
    if (move.layer === 1) {
      assert.equal(countMoved(move.perm), 12);
    } else {
      assert.equal(countMoved(move.perm), 20);
    }
  }
});

test("two neighbouring face turns multiply to order 105 or 63", () => {
  const puzzle = buildPuzzle("cube 3", cubeShape(), cubeCuts(3));
  const right = puzzle.moves.find((m) => m.axis[0] === 1 && m.layer === 2);
  const up = puzzle.moves.find((m) => m.axis[1] === 1 && m.layer === 2);
  const order = permutationOrder(combine(right.perm, up.perm));
  assert.ok(order === 105 || order === 63);
});

test("2x2x2 cube has 24 stickers and 3 moves", () => {
  const puzzle = buildPuzzle("cube 2", cubeShape(), cubeCuts(2));
  assert.equal(puzzle.stickers.length, 24);
  assert.equal(puzzle.moves.length, 3);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 4);
    assert.equal(countMoved(move.perm), 12);
  }
});

test("4x4x4 cube has 96 stickers", () => {
  const puzzle = buildPuzzle("cube 4", cubeShape(), cubeCuts(4));
  assert.equal(puzzle.stickers.length, 96);
  assert.equal(puzzle.moves.length, 12);
});

test("skewb has 30 stickers and 4 moves of order 3", () => {
  const puzzle = buildPuzzle("skewb", cubeShape(), skewbCuts());
  assert.equal(puzzle.stickers.length, 30);
  assert.equal(puzzle.moves.length, 4);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 3);
  }
});

test("pyraminx has 36 stickers", () => {
  const puzzle = buildPuzzle("pyraminx", tetrahedronShape(), pyraminxCuts());
  assert.equal(puzzle.stickers.length, 36);
  assert.ok(puzzle.moves.length > 0);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 3);
  }
});

test("a cut at a strange angle gives no moves and a reason", () => {
  const cuts = [{ normal: [1, 2, 3], offset: 0.5 }];
  const puzzle = buildPuzzle("strange", cubeShape(), cuts);
  assert.equal(puzzle.moves.length, 0);
  assert.equal(puzzle.rejected.length, 1);
  assert.ok(puzzle.rejected[0].reason.length > 0);
});

test("a diagonal cut still turns by a half turn", () => {
  const cuts = [{ normal: [1, 1, 0], offset: 0.5 }];
  const puzzle = buildPuzzle("diagonal", cubeShape(), cuts);
  assert.equal(puzzle.moves.length, 1);
  assert.equal(puzzle.moves[0].order, 2);
});

test("an open shape gives an error", () => {
  const planes = [
    { normal: [1, 0, 0], offset: 1 },
    { normal: [-1, 0, 0], offset: 1 },
  ];
  assert.throws(() => buildPuzzle("open", planes, []));
});

test("exported file is consistent with the geometry", () => {
  const puzzle = buildPuzzle("cube 3", cubeShape(), cubeCuts(3));
  const file = makePuzzleFile(puzzle, "colors");
  assert.equal(file.slots, 54);
  assert.equal(file.solved.length, 54);
  assert.equal(file.tokens.length, 6);
  assert.equal(file.pieces.length, 26);
  for (const name of Object.keys(file.moves)) {
    const perm = file.moves[name].perm;
    assert.ok(isPermutation(perm));
    const info = file.geometry.move_axes[name];
    const angle = (info.angle_deg * Math.PI) / 180;
    for (let i = 0; i < perm.length; i++) {
      if (perm[i] === i) {
        continue;
      }
      const rotated = rotateAroundLine(file.geometry.slot_positions[i], info.axis, info.center, angle);
      assert.ok(samePoint(rotated, file.geometry.slot_positions[perm[i]]));
    }
  }
});

test("number labels give every slot its own token", () => {
  const puzzle = buildPuzzle("cube 2", cubeShape(), cubeCuts(2));
  const file = makePuzzleFile(puzzle, "numbers");
  assert.equal(file.tokens.length, 24);
  assert.deepEqual(file.solved, file.solved.map((value, index) => index));
});

test("megaminx has 132 stickers and 12 moves of order 5", () => {
  const puzzle = buildPuzzle("megaminx", dodecahedronShape(), dodecahedronCuts(0.75));
  assert.equal(puzzle.faceCount, 12);
  assert.equal(puzzle.stickers.length, 132);
  assert.equal(puzzle.moves.length, 12);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 5);
    assert.ok(isPermutation(move.perm));
  }
});

function shiftPlanes(planes, shift) {
  const result = [];
  for (const plane of planes) {
    const extra = plane.normal[0] * shift[0] + plane.normal[1] * shift[1] + plane.normal[2] * shift[2];
    result.push({ normal: plane.normal, offset: plane.offset + extra });
  }
  return result;
}

function pyramidPlanes(sides, height) {
  const planes = [{ normal: [0, -1, 0], offset: 1 }];
  const slope = 1 / (1 + height);
  for (let i = 0; i < sides; i++) {
    const angle = (2 * Math.PI * i) / sides;
    planes.push({
      normal: [Math.cos(angle), slope, Math.sin(angle)],
      offset: height / (1 + height),
    });
  }
  return planes;
}

function boxPlanes(halfX, halfY, halfZ) {
  return [
    { normal: [1, 0, 0], offset: halfX },
    { normal: [-1, 0, 0], offset: halfX },
    { normal: [0, 1, 0], offset: halfY },
    { normal: [0, -1, 0], offset: halfY },
    { normal: [0, 0, 1], offset: halfZ },
    { normal: [0, 0, -1], offset: halfZ },
  ];
}

test("a cube far from the origin still gets all 9 moves", () => {
  const shift = [5, -3, 2];
  const puzzle = buildPuzzle("shifted", shiftPlanes(cubeShape(), shift), shiftPlanes(cubeCuts(3), shift));
  assert.equal(puzzle.stickers.length, 54);
  assert.equal(puzzle.moves.length, 9);
  for (const move of puzzle.moves) {
    assert.equal(move.order, 4);
  }
});

test("a long box cut into a square end turns by quarter turns", () => {
  const cuts = [{ normal: [0, 0, 1], offset: 0.5 }];
  const puzzle = buildPuzzle("box", boxPlanes(1, 1, 2), cuts);
  assert.equal(puzzle.moves.length, 1);
  assert.equal(puzzle.moves[0].order, 4);
});

test("a box with a rectangular section only half turns", () => {
  const cuts = [{ normal: [0, 0, 1], offset: 0.5 }];
  const puzzle = buildPuzzle("box", boxPlanes(1, 2, 2), cuts);
  assert.equal(puzzle.moves.length, 1);
  assert.equal(puzzle.moves[0].order, 2);
});

test("a square pyramid cut parallel to its base turns by quarter turns", () => {
  const shift = [4, 0, 0];
  const shape = shiftPlanes(pyramidPlanes(4, 2), shift);
  const cuts = shiftPlanes([{ normal: [0, 1, 0], offset: 0 }], shift);
  const puzzle = buildPuzzle("pyramid", shape, cuts);
  assert.equal(puzzle.faceCount, 5);
  assert.equal(puzzle.moves.length, 1);
  assert.equal(puzzle.moves[0].order, 4);
});

test("a hexagonal prism cut across turns by sixth turns", () => {
  const planes = [
    { normal: [0, 1, 0], offset: 1 },
    { normal: [0, -1, 0], offset: 1 },
  ];
  for (let i = 0; i < 6; i++) {
    const angle = (2 * Math.PI * i) / 6;
    planes.push({ normal: [Math.cos(angle), 0, Math.sin(angle)], offset: 1 });
  }
  const puzzle = buildPuzzle("prism", planes, [{ normal: [0, 1, 0], offset: 0 }]);
  assert.equal(puzzle.moves.length, 1);
  assert.equal(puzzle.moves[0].order, 6);
});

test("shape faces report normal, distance and area", () => {
  const puzzle = buildPuzzle("cube", cubeShape(), []);
  assert.equal(puzzle.shapeFaces.length, 6);
  assert.ok(Math.abs(puzzle.shapeFaces[0].area - 4) < 0.0001);
  assert.equal(puzzle.shapeVertices.length, 8);
});
