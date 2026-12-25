// The page at `/boards/p1` as the server streamed it (page.txt), for the
// web build of main.jet: its `#jet-resume` element holds the shell's resume
// state joined by each streamed part's, as the page's own script joins them.
// Launch draws the screen from it. A read that ran again would post to the
// server: that ends this program.
import { readFileSync } from "node:fs";

class Element {
  constructor(tag) {
    this.tagName = tag.toUpperCase();
    this.children = [];
    this.style = {};
    this.textContent = "";
    this.id = "";
    this.parent = null;
  }
  appendChild(child) {
    child.parent = this;
    this.children.push(child);
    return child;
  }
  remove() {
    if (!this.parent) return;
    this.parent.children = this.parent.children.filter((child) => child !== this);
    this.parent = null;
  }
  addEventListener() {}
}
const sent = readFileSync("page.txt", "utf8");
const resume = new Element("script");
resume.id = "jet-resume";
const shell = JSON.parse(sent.match(/id="jet-resume">(.*?)<\/script>/)[1]);
const parts = [...sent.matchAll(/<script>__jetPart\((.*?)\)<\/script>/g)].flatMap((part) => JSON.parse(part[1]));
resume.textContent = JSON.stringify([...shell, ...parts]);

const body = new Element("body");
const all = () => [resume, ...body.children];
globalThis.document = {
  body,
  visibilityState: "visible",
  addEventListener() {},
  createElement: (tag) => new Element(tag),
  getElementById: (id) => all().find((element) => element.id === id) ?? null,
  querySelector: (selector) => all().find((element) => `#${element.id}` === selector) ?? null,
};
globalThis.location = { pathname: "/boards/p1", search: "", href: "http://crew.test/boards/p1" };
globalThis.fetch = async (address, options) => {
  if (options?.method !== "POST") throw new Error("no server");
  console.log(`a read ran again: ${address}`);
  process.exit(1);
};

const { jet_main } = await import("./app.js");
await jet_main();
const shown = document.getElementById("jet-app")?.children.map((child) => child.textContent) ?? [];
console.log(`shows: ${shown.join(" | ")}`);
console.log("no read ran again");
process.exit();
