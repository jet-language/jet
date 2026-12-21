#!/usr/bin/env node
// Seeds the decision history (rulings.jsonl + lineage.json) from what the
// repository already records. It is a dry run unless --write is given.
//
//   node App/why-backfill.mjs [--data DIR] [--repo ROOT] [--git ROOT]
//        [--refs dev,master] [--curated FILE] [--only curated,lineage,docs,git]
//        [--write] [--json]
//
// Sources, in the order they are applied:
//   curated  rulings and supersession edges someone wrote down by hand in a
//            JSON file (--curated): { "rulings": [...], "edges": [...] }.
//            An edge is { "successor": ID, "predecessor": ID, "topic"? }.
//   lineage  supersession edges between ballots, found in the ballots' own
//            text ("supersedes D-X", "D-X is replaced", "replaced by D-Y").
//   docs     the verdict of each review in Docs/Audits and Docs/Research
//            that states one.
//   git      removal and cutover commits that touched the syntax registry
//            or the spec and cite no ballot.
// Every mined text is scrubbed of machine and personal information first;
// anything still flagged after scrubbing is skipped, never written.
import { execFileSync } from 'node:child_process';
import { readdirSync, readFileSync, existsSync } from 'node:fs';
import { join, relative, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { findDataDir, projectRoot } from './paths.mjs';
import { machinePersonalInfo } from './personal-info.mjs';
import * as why from './why.mjs';

const ID_RE = /\bD-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*\b/g;
const BY = 'why-backfill';
const CITES_ID = /\bD-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*\d\b/;
const clip = (s, n) => {
  s = String(s ?? '').replace(/\s+/g, ' ').trim();
  return s.length > n ? `${s.slice(0, n - 1).trimEnd()}…` : s;
};
// Up to `max` characters, cut at a sentence end where one exists.
const sentences = (s, max) => {
  s = String(s ?? '').replace(/\s+/g, ' ').trim();
  if (s.length <= max) return s;
  const cut = s.slice(0, max);
  const end = Math.max(cut.lastIndexOf('. '), cut.lastIndexOf('; '));
  return end > max / 3 ? cut.slice(0, end + 1) : clip(s, max);
};
const cleanMd = (s) => String(s ?? '')
  .replace(/\*\*|__/g, '')
  .replace(/^\s*(?:>\s*|[-*+]\s+|\d+\.\s+)/gm, '')
  .replace(/\[([^\]]+)\]\([^)]+\)/g, '$1')
  .replace(/\s+/g, ' ')
  .trim();

function parseArgs(argv) {
  const opts = { write: false, json: false, only: null, refs: ['dev', 'master'] };
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    const next = () => { if (i + 1 >= argv.length) throw new Error(`${a} needs a value`); return argv[++i]; };
    if (a === '--write') opts.write = true;
    else if (a === '--json') opts.json = true;
    else if (a === '--data') opts.data = next();
    else if (a === '--repo') opts.repo = next();
    else if (a === '--git') opts.git = next();
    else if (a === '--refs') opts.refs = next().split(',').map(s => s.trim()).filter(Boolean);
    else if (a === '--curated') opts.curated = next();
    else if (a === '--only') opts.only = new Set(next().split(',').map(s => s.trim()));
    else if (a === '--help' || a === '-h') opts.help = true;
    else throw new Error(`unknown argument ${a}`);
  }
  return opts;
}

// ---- lineage between ballots --------------------------------------------------------
const VERB = '(?:supersed(?:e|es|ing)|replac(?:e|es|ing)|retir(?:e|es|ing)|revers(?:es|ing)|overturn(?:s|ing)?|withdraw(?:s|ing)?)';
const ACTIVE = new RegExp(`\\b${VERB}\\b(?!\\s+by\\b)([^.;:\\n]{0,40}?)\\b(D-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*)\\b`, 'gi');
const PASSIVE = new RegExp('\\b(D-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*)\\b[^.;:\\n]{0,30}?\\b(?:is|was|are|were|gets?|been)\\s+(?:superseded|replaced|retired|reversed|overturned|withdrawn)\\b(?!\\s+by\\b)', 'gi');
const BY_FORM = new RegExp('\\b(?:superseded|replaced|retired|reversed|overturned)\\s+by\\s+(D-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*)\\b', 'gi');
const NEGATED = /\b(?:not|never|without|no|nor|n't)\b[\s\w-]{0,12}$/i;

export function mineLineage(records, known) {
  const ballots = new Map(records.filter(r => r.kind === 'ballot').map(r => [r.id, r]));
  const have = new Set(known.map(e => `${e.successor}\u0000${e.predecessor}`));
  const out = new Map();
  const add = (successor, predecessor, via, evidence) => {
    const s = ballots.get(successor); const p = ballots.get(predecessor);
    if (!s || !p || s.id === p.id) return;
    if (s.status !== 'current' || p.status !== 'current') return;
    if ((p.date || '') > (s.date || '')) return;
    const key = `${s.id}\u0000${p.id}`;
    if (have.has(key) || have.has(`${p.id}\u0000${s.id}`) || out.has(key)) return;
    out.set(key, { successor: s.id, predecessor: p.id, via, evidence: clip(evidence, 160) });
  };
  // "supersedes D-X's prototype" replaces part of D-X, not D-X: skip it.
  const possessive = (at) => /^(?:=[A-Z])?['’]s\b/.test(text.slice(at));
  let text = '';
  for (const r of ballots.values()) {
    text = `${r.ruling} ${r.why}`;
    for (const m of text.matchAll(ACTIVE)) {
      if (NEGATED.test(text.slice(Math.max(0, m.index - 24), m.index)) || possessive(m.index + m[0].length)) continue;
      add(r.id, m[2], 'text', text.slice(Math.max(0, m.index - 30), m.index + m[0].length + 10));
    }
    for (const m of text.matchAll(PASSIVE)) {
      if (NEGATED.test(m[0].replace(/\b(?:superseded|replaced|retired|reversed|overturned|withdrawn)\b.*$/i, '')) || possessive(m.index + m[1].length)) continue;
      add(r.id, m[1], 'text', text.slice(Math.max(0, m.index - 10), m.index + m[0].length + 10));
    }
    for (const m of text.matchAll(BY_FORM)) {
      if (NEGATED.test(text.slice(Math.max(0, m.index - 24), m.index))) continue;
      add(m[1], r.id, 'text', text.slice(Math.max(0, m.index - 30), m.index + m[0].length + 10));
    }
  }
  // Numbered series (D-X1 then D-X2) are deliberately not edges: sampled by
  // hand, nearly every later ballot in a series refines or extends the
  // earlier one rather than replacing it.
  return [...out.values()].sort((a, b) => a.successor.localeCompare(b.successor) || a.predecessor.localeCompare(b.predecessor));
}

// ---- review verdicts --------------------------------------------------------------------
function markdownFiles(root, dirs) {
  const out = [];
  const walk = (dir) => {
    if (!existsSync(dir)) return;
    for (const e of readdirSync(dir, { withFileTypes: true })) {
      const f = join(dir, e.name);
      if (e.isDirectory()) walk(f);
      else if (e.name.endsWith('.md') && e.name !== 'README.md') out.push(f);
    }
  };
  for (const d of dirs) walk(join(root, d));
  return out.sort();
}

function paragraphFrom(lines, i) {
  const out = [];
  for (; i < lines.length && lines[i].trim(); i++) out.push(lines[i]);
  return out.join('\n');
}

// A paragraph that ends in ':' introduces the block after it: keep both.
function paragraphWithList(lines, i) {
  const first = paragraphFrom(lines, i);
  if (!/:\s*$/.test(first)) return first;
  let j = i + first.split('\n').length;
  while (j < lines.length && !lines[j].trim()) j++;
  if (j >= lines.length || /^#{1,6}\s/.test(lines[j].trim())) return first;
  return `${first}\n${paragraphFrom(lines, j)}`;
}

// The first prose paragraph from line i on, stopping at the next heading.
function proseAfter(lines, i) {
  for (; i < lines.length; i++) {
    const line = lines[i].trim();
    if (!line) continue;
    if (/^#{1,6}\s/.test(line)) return null;
    if (/^(\||```|<|---)/.test(line)) { while (i < lines.length && lines[i].trim()) i++; continue; }
    return paragraphWithList(lines, i);
  }
  return null;
}

export function verdictOf(text) {
  const lines = text.split('\n');
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const heading = line.match(/^#{2,4}\s+(.*)$/);
    if (heading) {
      if (/^(?:[\d.]+\s*)?(?:Executive |Family |Final )?Verdicts?\b/i.test(heading[1]) && !/\btable\b/i.test(heading[1])) {
        const para = proseAfter(lines, i + 1);
        if (para) return { verdict: para, line: i + 1 };
      }
      continue;
    }
    // An inline verdict opens its own paragraph: "Verdict: holds." or "**Verdict.** ...".
    const opensParagraph = i === 0 || !lines[i - 1].trim();
    if (opensParagraph && /^\s*(?:\*\*)?(?:Executive |Family )?Verdict\b[^|\n]{0,40}?[:.]/.test(line)) return { verdict: paragraphWithList(lines, i), line: i + 1 };
  }
  return null;
}

function rejectedOptions(text) {
  const lines = text.split('\n');
  const out = [];
  let inside = false;
  for (const line of lines) {
    const h = line.match(/^#{2,4}\s+(.*)$/);
    if (h) { inside = /\b(alternatives?|ruled out|rejected|not chosen|options considered)\b/i.test(h[1]); continue; }
    if (!inside) continue;
    const b = line.match(/^\s*[-*]\s+(.*)$/);
    if (!b) continue;
    const item = cleanMd(b[1]);
    const m = item.match(/^(.{3,120}?)\s+(?:—|–|-|:)\s+(.{8,})$/);
    if (m) out.push({ option: clip(m[1], 160), why_not: clip(m[2], 300) });
    if (out.length >= 6) break;
  }
  return out;
}

function introOf(lines) {
  const h1 = lines.findIndex(l => /^#\s/.test(l));
  for (let i = h1 + 1; i < lines.length; i++) {
    const line = lines[i].trim();
    if (!line) continue;
    if (/^#{1,6}\s/.test(line)) return null;
    if (/^(\*\*)?(date|status|card|cards|author|reviewer|scope|commit|branch|compiler|base|source|sources|ballot|decision|owner|reviewed document|review gate|authority)\b[^:]{0,20}:/i.test(line)
      || /^(\||```|<|---|>)/.test(line)) { while (i < lines.length && lines[i].trim()) i++; continue; }
    const para = paragraphFrom(lines, i);
    // A lead-in to a list ("Sources read in this session:") is not an intro.
    if (/:\s*$/.test(para)) { i += para.split('\n').length; continue; }
    return para;
  }
  return null;
}

function addDates(gitRoot, refs, paths) {
  const dates = new Map();
  if (!gitRoot) return dates;
  try {
    const log = execFileSync('git', ['-C', gitRoot, 'log', ...refs, '--diff-filter=A', '--name-only', '--format=@%as', '--', ...paths],
      { encoding: 'utf8', maxBuffer: 64 << 20, stdio: ['ignore', 'pipe', 'ignore'] });
    let date = '';
    for (const line of log.split('\n')) {
      if (line.startsWith('@')) date = line.slice(1);
      else if (line.trim()) dates.set(line.trim(), date); // oldest add wins: log runs newest first
    }
  } catch { /* no history: dated filenames only */ }
  return dates;
}

export function mineDocs(repoRoot, { gitRoot, refs, matcher }) {
  const dirs = ['Docs/Audits', 'Docs/Research'];
  const files = markdownFiles(repoRoot, dirs);
  const added = addDates(gitRoot, refs, dirs);
  const rulings = []; const skipped = [];
  for (const file of files) {
    const rel = relative(repoRoot, file).split('\\').join('/');
    const text = readFileSync(file, 'utf8');
    const found = verdictOf(text);
    if (!found) { skipped.push({ source: rel, reason: 'no verdict' }); continue; }
    const verdict = cleanMd(found.verdict).replace(/^(?:Executive |Family )?Verdicts?\s*(?:on [^:.]{1,40})?\s*[:.]\s*/i, '');
    if (/\b(NEEDS BALLOT|NOT MEASURED)\b/.test(verdict)) { skipped.push({ source: rel, reason: 'verdict defers to a ballot' }); continue; }
    if (verdict.length < 12) { skipped.push({ source: rel, reason: 'verdict too short' }); continue; }
    const lines = text.split('\n');
    const title = cleanMd((lines.find(l => /^#\s/.test(l)) || '').replace(/^#\s+/, '')) || rel;
    const date = (rel.match(/(\d{4}-\d{2}-\d{2})/) || [])[1] || added.get(rel) || '';
    if (!date) { skipped.push({ source: rel, reason: 'no date' }); continue; }
    const intro = introOf(lines);
    const cited = [...new Set(text.match(ID_RE) || [])].slice(0, 12);
    const row = {
      topic: why.classifyTopic({ title, text: `${verdict} ${intro || ''}` }),
      // A review's verdict stands as written, pass or fail, until a later
      // review replaces it; its text says which way it went.
      status: 'current',
      title: clip(title, 200),
      ruling: sentences(verdict, 700),
      why: intro ? sentences(cleanMd(intro), 700) : `The review in ${rel} reached this verdict; its body gives the evidence.`,
      rejected: rejectedOptions(text),
      date,
      sources: [`doc:${rel}#L${found.line}`, ...cited],
      by: BY,
      via: 'review',
    };
    for (const key of ['title', 'ruling', 'why']) row[key] = why.scrubText(row[key], matcher);
    row.rejected = row.rejected.map(x => ({ option: why.scrubText(x.option, matcher), why_not: why.scrubText(x.why_not, matcher) }));
    const leaked = why.personalInfoIn(row, matcher);
    if (leaked.length) { skipped.push({ source: rel, reason: 'personal information after scrubbing' }); continue; }
    rulings.push(row);
  }
  return { rulings, skipped, scanned: files.length };
}

// ---- cutover commits -----------------------------------------------------------------
const GIT_PATHS = ['Compiler/JetFoundation/Data/Syntax', 'Docs/Spec/spec.md', 'Docs/Spec/syntax-decisions.md'];
const GIT_GREP = '^(delete|remove|cut ?over|replace|retire|unify|drop|fold|collapse)';
// Batch landings and work steps (a card stage, a docs or test chore) record
// how work landed, not a ruling.
const BATCH = /(with \d+ more landed together|BugSweep|GoldC|fallibility sweep|\bsweep\b|^(?:docs|tests?|ci|chore|guards?)\s*:|#\d+ c\d+ S\d+)/i;

function section(body, label) {
  const lines = body.split('\n');
  const at = lines.findIndex(l => new RegExp(`^${label}\\b`, 'i').test(l.trim()));
  if (at < 0) return null;
  const first = lines[at].trim().replace(new RegExp(`^${label}\\s*:?\\s*`, 'i'), '');
  const rest = [];
  for (let i = at + 1; i < lines.length && lines[i].trim(); i++) rest.push(lines[i]);
  return { first, rest };
}

function firstBullet(lines) {
  const out = [];
  for (const line of lines) {
    if (/^\s*[-*]\s+/.test(line)) { if (out.length) break; out.push(line.replace(/^\s*[-*]\s+/, '')); }
    else if (out.length) out.push(line);
  }
  return out.join(' ');
}

const paragraphs = (body) => body.split(/\n\s*\n/).map(p => p.trim()).filter(Boolean);

export function mineGit(gitRoot, { refs, matcher, cited = new Set() }) {
  const rulings = []; const skipped = [];
  let log;
  try {
    log = execFileSync('git', ['-C', gitRoot, 'log', ...refs, '--no-merges', '-E', '-i', `--grep=${GIT_GREP}`,
      '--format=%h%x1f%as%x1f%s%x1f%b%x1e', '--', ...GIT_PATHS], { encoding: 'utf8', maxBuffer: 64 << 20, stdio: ['ignore', 'pipe', 'ignore'] });
  } catch (e) {
    return { rulings, skipped: [{ source: 'git', reason: `git log failed: ${e.message.split('\n')[0]}` }], scanned: 0 };
  }
  // Oldest first, and one ruling per subject: the same change landed on two
  // branches is one ruling.
  const commits = log.split('\x1e').map(s => s.replace(/^\n/, '')).filter(Boolean).map(s => {
    const [hash, date, subject, body = ''] = s.split('\x1f');
    return { hash, date, subject, body: body.trim() };
  }).reverse();
  const isCited = (hash) => [...cited].some(h => h && (h.startsWith(hash) || hash.startsWith(h)));
  const citedSubjects = new Set(commits.filter(c => isCited(c.hash)).map(c => c.subject));
  const seenSubjects = new Set();
  for (const c of commits) {
    const source = `git:${c.hash}`;
    if (isCited(c.hash) || citedSubjects.has(c.subject)) { skipped.push({ source, reason: 'cited by a curated ruling' }); continue; }
    if (seenSubjects.has(c.subject)) { skipped.push({ source, reason: 'same change as an earlier commit' }); continue; }
    seenSubjects.add(c.subject);
    if (CITES_ID.test(`${c.subject}\n${c.body}`)) { skipped.push({ source, reason: 'cites a ballot' }); continue; }
    if (BATCH.test(c.subject) || BATCH.test(c.body.split('\n')[0] || '')) { skipped.push({ source, reason: 'batch commit' }); continue; }
    const changed = section(c.body, 'What changed') || section(c.body, 'What');
    const whySec = section(c.body, 'Why');
    // Only a commit that states its reason in a "Why:" paragraph becomes a
    // ruling; guessing the reason from the description would invent one.
    if (!whySec) { skipped.push({ source, reason: 'states no "Why:" reason' }); continue; }
    const paras = paragraphs(c.body).filter(p => !/^(proof|what changed|what|why|tests?|verification|base)\b/i.test(p));
    let ruling = changed ? (firstBullet(changed.rest) || [changed.first, ...changed.rest].join(' ')) : (paras[0] || c.subject);
    const reason = [whySec.first, ...whySec.rest].join(' ');
    ruling = cleanMd(ruling);
    const row = {
      topic: why.classifyTopic({ title: c.subject, text: c.body }),
      status: 'current',
      title: clip(c.subject, 200),
      ruling: sentences(ruling, 700),
      why: sentences(cleanMd(reason), 700),
      rejected: [],
      date: c.date,
      sources: [source],
      by: BY,
      via: 'commit',
    };
    for (const key of ['title', 'ruling', 'why']) row[key] = why.scrubText(row[key], matcher);
    if (why.personalInfoIn(row, matcher).length) { skipped.push({ source, reason: 'personal information after scrubbing' }); continue; }
    rulings.push(row);
  }
  return { rulings, skipped, scanned: commits.length };
}

// ---- curated input ----------------------------------------------------------------------
function readCurated(file) {
  if (!file) return { rulings: [], edges: [] };
  const doc = JSON.parse(readFileSync(file, 'utf8'));
  return { rulings: doc.rulings || [], edges: doc.edges || [] };
}

// ---- main ---------------------------------------------------------------------------------
export function backfill(opts) {
  const dataDir = opts.data ? resolve(opts.data) : findDataDir();
  if (!dataDir || !existsSync(join(dataDir, 'tower.json'))) throw new Error('no Tower board found: pass --data DIR');
  const repoRoot = resolve(opts.repo || projectRoot(dataDir) || '.');
  const gitRoot = opts.git ? resolve(opts.git) : repoRoot;
  const refs = opts.refs?.length ? opts.refs : ['HEAD'];
  const matcher = opts.matcher || machinePersonalInfo();
  const want = (s) => !opts.only || opts.only.has(s);
  const curated = want('curated') ? readCurated(opts.curated) : { rulings: [], edges: [] };
  const cited = new Set(curated.rulings.flatMap(r => [].concat(r.sources || r.source || [])).map(s => String(s).replace(/^git:/, '')));
  const curatedRulings = curated.rulings.map(r => ({ by: BY, via: 'curated', ...r }));
  for (const r of curatedRulings) why.normalizeRuling(r, { matcher }); // refuse bad input before anything is written

  const { records, edges } = why.loadRecords(dataDir, matcher);
  const curatedEdges = curated.edges.map(e => ({ successor: e.successor, predecessor: e.predecessor, topic: e.topic, via: 'curated' }));
  const mined = want('lineage') ? mineLineage(records, [...edges, ...curatedEdges]) : [];
  const docs = want('docs') ? mineDocs(repoRoot, { gitRoot, refs, matcher }) : { rulings: [], skipped: [], scanned: 0 };
  const git = want('git') ? mineGit(gitRoot, { refs, matcher, cited }) : { rulings: [], skipped: [], scanned: 0 };

  const plan = {
    dataDir, rulings: { curated: curatedRulings, docs: docs.rulings, git: git.rulings },
    edges: { curated: curatedEdges, mined },
    skipped: [...docs.skipped, ...git.skipped],
    scanned: { docs: docs.scanned, commits: git.scanned, ballots: records.filter(r => r.kind !== 'ruling').length },
  };
  if (!opts.write) return { plan, written: null };

  // Refuse a bad edge before anything is written, as rulings are refused above.
  const edgesToWrite = [...curatedEdges, ...mined];
  for (const e of edgesToWrite) why.checkLineage(dataDir, e.successor, { topic: e.topic, supersedes: [e.predecessor] });
  const written = { rulings: [], edges: [] };
  const all = [...curatedRulings, ...docs.rulings, ...git.rulings];
  if (all.length) written.rulings = why.recordRulings(dataDir, all, { matcher }).results;
  for (const e of edgesToWrite) {
    why.updateLineage(dataDir, e.successor, { topic: e.topic, supersedes: [e.predecessor], via: e.via });
    written.edges.push(`${e.successor} <- ${e.predecessor}`);
  }
  return { plan, written };
}

function printPlan({ plan, written }) {
  const lines = [];
  const r = plan.rulings;
  lines.push(`scanned: ${plan.scanned.ballots} ballots, ${plan.scanned.docs} review docs, ${plan.scanned.commits} commits`);
  lines.push(`rulings: ${r.curated.length} curated, ${r.docs.length} from reviews, ${r.git.length} from commits`);
  lines.push(`edges:   ${plan.edges.curated.length} curated, ${plan.edges.mined.length} mined from ballot text`);
  lines.push(`skipped: ${plan.skipped.length}`);
  for (const [label, list] of Object.entries(r)) for (const x of list) lines.push(`  ruling[${label}] ${x.date} ${x.status.padEnd(8)} ${x.topic.padEnd(20)} ${clip(x.title, 90)}`);
  for (const e of [...plan.edges.curated, ...plan.edges.mined]) lines.push(`  edge[${e.via}] ${e.successor} <- ${e.predecessor}${e.evidence ? `  (${e.evidence})` : ''}`);
  for (const s of plan.skipped) lines.push(`  skip ${s.source}: ${s.reason}`);
  if (written) {
    const fresh = written.rulings.filter(x => !x.duplicate).length;
    lines.push(`wrote ${fresh} new ruling${fresh === 1 ? '' : 's'} (${written.rulings.length - fresh} already recorded), ${written.edges.length} lineage edge${written.edges.length === 1 ? '' : 's'}`);
  } else lines.push('dry run: pass --write to record these');
  return lines.join('\n');
}

const HELP = `usage: node App/why-backfill.mjs [--data DIR] [--repo ROOT] [--git ROOT] [--refs dev,master]
                                [--curated FILE] [--only curated,lineage,docs,git] [--write] [--json]`;

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
  try {
    const opts = parseArgs(process.argv.slice(2));
    if (opts.help) { console.log(HELP); process.exit(0); }
    const result = backfill(opts);
    if (opts.json) console.log(JSON.stringify({ ...result, plan: { ...result.plan, dataDir: undefined } }, null, 2));
    else console.log(printPlan(result));
  } catch (e) {
    console.error(`why-backfill: ${e.message}`);
    process.exit(e.code === 'E_USAGE' ? 2 : 1);
  }
}
