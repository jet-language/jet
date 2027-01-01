// Prints each complete LSP frame of a recorded stream as one JSON line, so a
// case can read the wire traffic between Zed and the server with `json: stdout
// ndjson`. A missing file is an empty stream; a frame still being written is
// left for the next read.
const fs = require("fs");

let data = Buffer.alloc(0);
try {
  data = fs.readFileSync(process.argv[2]);
} catch (error) {
  if (error.code !== "ENOENT") throw error;
}
let offset = 0;
for (;;) {
  const end = data.indexOf("\r\n\r\n", offset);
  if (end < 0) break;
  const header = data.subarray(offset, end).toString("latin1");
  const length = /Content-Length:\s*(\d+)/i.exec(header);
  if (!length) throw new Error(`frame at byte ${offset} has no Content-Length`);
  const start = end + 4;
  const stop = start + Number(length[1]);
  if (stop > data.length) break;
  process.stdout.write(JSON.stringify(JSON.parse(data.subarray(start, stop).toString("utf8"))) + "\n");
  offset = stop;
}
