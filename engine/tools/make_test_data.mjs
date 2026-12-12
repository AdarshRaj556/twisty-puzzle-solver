import { writeFileSync, copyFileSync } from "node:fs";
import { buildPuzzle } from "../../src/core/build.js";
import { makePuzzleFile } from "../../src/core/exporter.js";
import {
  cubeShape,
  cubeCuts,
  skewbCuts,
  tetrahedronShape,
  pyraminxCuts,
  dodecahedronShape,
  dodecahedronCuts,
} from "../../src/core/presets.js";

const outputFolder = new URL("../tests/data/", import.meta.url).pathname;

function save(name, shape, cuts, labelMode, keepGeometry) {
  const puzzle = buildPuzzle(name, shape, cuts);
  const file = makePuzzleFile(puzzle, labelMode);
  if (!keepGeometry) {
    delete file.geometry;
  }
  writeFileSync(outputFolder + name + ".json", JSON.stringify(file));
  console.log(name, file.slots, "slots", Object.keys(file.moves).length, "moves");
}

save("cube2", cubeShape(), cubeCuts(2), "colors", false);
save("cube3", cubeShape(), cubeCuts(3), "colors", false);
save("cube2_numbers", cubeShape(), cubeCuts(2), "numbers", false);
save("skewb", cubeShape(), skewbCuts(), "colors", false);
save("pyraminx", tetrahedronShape(), pyraminxCuts(), "colors", false);
save("megaminx", dodecahedronShape(), dodecahedronCuts(0.75), "colors", false);

copyFileSync(new URL("../../examples/prism_painted.json", import.meta.url).pathname, outputFolder + "prism_painted.json");
