import createEngine from "./engine.mjs";

// Each solve runs the same CLI in a fresh worker with an in-memory filesystem.
export async function solve({ puzzle, current, goal }) {
  const output = [];
  const engine = await createEngine({ print: line => output.push(line) });
  engine.FS.writeFile("/puzzle.json", JSON.stringify(puzzle));
  engine.FS.writeFile("/request.json", JSON.stringify({ current, goal }));
  engine.callMain(["solve", "/puzzle.json", "/request.json"]);
  return JSON.parse(output.join("\n"));
}
