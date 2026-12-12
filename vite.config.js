import { defineConfig } from "vite";
import { spawn } from "node:child_process";
import { existsSync, mkdtempSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";

const projectFolder = new URL(".", import.meta.url).pathname;
const enginePath = join(projectFolder, "engine/build/engine");
const runnerPath = join(projectFolder, "engine/tools/run_capped.sh");
const MEMORY_LIMIT_MB = "1000";
const TIME_LIMIT_SECONDS = "60";
const BODY_LIMIT_BYTES = 5 * 1024 * 1024;

function readBody(request) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let total = 0;
    request.on("data", (chunk) => {
      total += chunk.length;
      if (total > BODY_LIMIT_BYTES) {
        reject(new Error("request is too large"));
        request.destroy();
        return;
      }
      chunks.push(chunk);
    });
    request.on("end", () => resolve(Buffer.concat(chunks).toString("utf8")));
    request.on("error", reject);
  });
}

function runEngine(puzzle, current, goal) {
  return new Promise((resolve) => {
    const folder = mkdtempSync(join(tmpdir(), "puzzle-engine-"));
    const puzzlePath = join(folder, "puzzle.json");
    const requestPath = join(folder, "request.json");
    writeFileSync(puzzlePath, JSON.stringify(puzzle));
    writeFileSync(requestPath, JSON.stringify({ current: current, goal: goal, options: { quality: "short" } }));

    const child = spawn(runnerPath, [MEMORY_LIMIT_MB, TIME_LIMIT_SECONDS, enginePath, "solve", puzzlePath, requestPath]);
    let output = "";
    child.stdout.on("data", (chunk) => {
      output += chunk.toString("utf8");
    });
    child.on("close", () => {
      rmSync(folder, { recursive: true, force: true });
      const lines = output.split("\n");
      const jsonLine = lines.find((line) => line.startsWith("{"));
      if (jsonLine) {
        resolve(jsonLine);
        return;
      }
      const stopped = lines.find((line) => line.startsWith("STOPPED"));
      const reason = stopped ? stopped : "the engine produced no answer";
      resolve(JSON.stringify({ status: "unknown", reason: "engine_stopped", detail: reason }));
    });
    child.on("error", () => {
      rmSync(folder, { recursive: true, force: true });
      resolve(JSON.stringify({ status: "unknown", reason: "engine_could_not_start" }));
    });
  });
}

function engineBridge() {
  return {
    name: "engine-bridge",
    configureServer(server) {
      server.middlewares.use("/api/engine-status", (request, response) => {
        response.setHeader("Content-Type", "application/json");
        response.end(JSON.stringify({ available: existsSync(enginePath) && existsSync(runnerPath) }));
      });

      server.middlewares.use("/api/solve", async (request, response) => {
        response.setHeader("Content-Type", "application/json");
        if (request.method !== "POST") {
          response.statusCode = 405;
          response.end(JSON.stringify({ status: "unknown", reason: "use_post" }));
          return;
        }
        if (!existsSync(enginePath) || !existsSync(runnerPath)) {
          response.statusCode = 503;
          response.end(JSON.stringify({ status: "unknown", reason: "engine_not_built" }));
          return;
        }
        try {
          const body = JSON.parse(await readBody(request));
          if (!body.puzzle || !Array.isArray(body.current) || !Array.isArray(body.goal)) {
            response.statusCode = 400;
            response.end(JSON.stringify({ status: "unknown", reason: "bad_request" }));
            return;
          }
          response.end(await runEngine(body.puzzle, body.current, body.goal));
        } catch (error) {
          response.statusCode = 400;
          response.end(JSON.stringify({ status: "unknown", reason: "bad_request" }));
        }
      });
    },
  };
}

export default defineConfig(({ command, isPreview }) => ({
  base: command === "build" || isPreview ? "/twisty-puzzle-solver/" : "/",
  plugins: [engineBridge()],
}));
