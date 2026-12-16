import path from "node:path";
import { pathToFileURL } from "node:url";

const outDir = path.resolve(process.argv[2]);
const runtimeUrl = pathToFileURL(path.join(outDir, "jet_dom_runtime.js")).href;
const wasmUrl = pathToFileURL(path.join(outDir, "app.wasm")).href;
const { instantiateWasm, readWebWitness } = await import(runtimeUrl);
const { exports } = await instantiateWasm(wasmUrl);
const status = await exports.jet_export_run();
if (status !== 0) {
  console.error("unexpected web exit status:", status);
  process.exit(1);
}
const rec = readWebWitness(exports);
console.log(
  `witness: enabled=${rec.enabled} blocks=${rec.liveBlocks} handles=${rec.liveJsHandles} doubleFrees=${rec.doubleFrees}`,
);
if (!rec.enabled || rec.liveBlocks !== 0 || rec.liveJsHandles !== 0 || rec.doubleFrees !== 0) {
  process.exit(1);
}
