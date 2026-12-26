const fs = require("node:fs")
if (fs.readlinkSync("dangling") !== "absent") throw Error("changed link")
