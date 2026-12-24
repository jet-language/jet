import { readFileSync } from "node:fs";

const text = readFileSync(process.argv[2], "utf8");
let records = 0;
let tree;
for (let round = 0; round < 20; round += 1) {
  tree = JSON.parse(text);
  records += tree.length;
}
let score = 0;
let passed = 0;
let cityBytes = 0;
for (const item of tree) {
  score += item.score;
  if (item.ok) passed += 1;
  cityBytes += Buffer.byteLength(item.city);
}
console.log(`records ${records} score ${score} passed ${passed} city_bytes ${cityBytes}`);
