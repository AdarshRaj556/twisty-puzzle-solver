import { solve } from "./solve.mjs";

self.onmessage = async ({ data }) => {
  try {
    self.postMessage(await solve(data));
  } catch (error) {
    console.error(error);
    self.postMessage({ status: "unknown", reason: "browser_engine_failed" });
  }
};
