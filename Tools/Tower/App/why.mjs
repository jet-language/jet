// Decision history ("why") — one searchable view over every ruling Jet made.
//
// Single source of truth:
//   - ballots and verdicts live only in tower.json + history/*.json;
//   - rulings made outside a ballot (owner chat, audits, cutover commits)
//     live in <data>/rulings.jsonl, one JSON object per line;
//   - topic and supersession facts about ballots live in <data>/lineage.json.
// <data>/why.sqlite is a derived, gitignored index (node:sqlite + FTS5). It
// is rebuilt from those files whenever their content changes, so it never
// holds a fact the files do not.
import { DatabaseSync } from 'node:sqlite';
import { createHash } from 'node:crypto';
import { existsSync, readFileSync, renameSync, rmSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { TowerError } from './store.mjs';
import { writeTextAtomic } from './paths.mjs';
import { withLock } from './lock.mjs';
import { machinePersonalInfo } from './personal-info.mjs';

export const RULINGS_FILE = 'rulings.jsonl';
export const LINEAGE_FILE = 'lineage.json';
export const INDEX_FILE = 'why.sqlite';
const SCHEMA = 1;
const fail = (code, msg) => { throw new TowerError(code, msg); };

export const WHY_STATUSES = ['current', 'superseded', 'rejected', 'open'];
export const RULING_STATUSES = ['current', 'superseded', 'rejected'];

// ---- topics -------------------------------------------------------------------
// Sixteen fixed topics. A lineage entry or ruling names its topic; anything
// else gets the deterministic keyword classifier below.
export const WHY_TOPICS = [
  'syntax', 'markers', 'ownership-memory', 'effects-authority', 'types-traits', 'errors',
  'concurrency', 'strings-collections', 'modules-packages', 'compiler-ir-backend', 'jetpack-nix',
  'cli-tooling', 'web-app-db', 'ffi-interop', 'testing-diagnostics', 'safety-policy',
];

const TOPIC_WORDS = {
  'syntax': /\b(keyword|syntax|sigil|spelling|spell|grammar|parser?|lexer|literal|operator|lambda|brace|arrow|semicolon|token|glyph|punctuation|shadowing|comment|loop|match arm|indent)/gi,
  'markers': /(#[A-Z][A-Za-z]+|\bmarkers?\b|\battribute|\bannotation|\bderive)/g,
  'ownership-memory': /\b(ownership|borrow|move[sd]?\b|copy|memory|allocat|arena|lifetime|leak|linear|weak|place|pointer|garbage|\bgc\b|stack|heap|drop\b|aliasing|refcount)/gi,
  'effects-authority': /\b(effects?\b|authority|capabilit|#FX|permission|grant|deny|denies|sandbox|purity|pure\b)/gi,
  'types-traits': /\b(types?\b|traits?\b|generic|interface|struct|enum|union|distinct|alias|impl\b|inference|integer|float|numeric|overflow|conversion|typestate)/gi,
  'errors': /\b(errors?\b|fail|failure|panic|result\b|err\b|optional|nullable|recover|retry)/gi,
  'concurrency': /\b(concurren|tasks?\b|async|await|threads?\b|fiber|channel|actor|parallel|race|mutex|atomic|spawn|scheduler|cancel)/gi,
  'strings-collections': /\b(strings?\b|text\b|utf|unicode|chars?\b|format|interpolat|lists?\b|arrays?\b|maps?\b|sets?\b|collection|slices?\b|builder|buffer|bytes)/gi,
  'modules-packages': /\b(modules?\b|packages?\b|imports?\b|exports?\b|visibility|public|private|namespace|prelude|dependenc)/gi,
  'compiler-ir-backend': /\b(compiler|codegen|backend|\bir\b|mir|tir|llvm|optimi[sz]|inlin|register|lowering|bootstrap|self-host|comptime|metaprogram|interpreter|tier|O[012]\b|linker|abi\b|runtime|cold compile|perf)/gi,
  'jetpack-nix': /\b(jetpack|nix|lockfile|registry|reproducib|vendor|build recipe|jetos|cache)/gi,
  'cli-tooling': /\b(cli\b|command|tooling|editor|lsp|fmt|formatter|debugger|profil|tower|ballot|agents?\b|docs?\b|release|ci\b|board|card)/gi,
  'web-app-db': /\b(web|http|browser|html|css|wasm|server|routes?\b|database|\bdb\b|sql|\bui\b|gui|widget|apps?\b|frontend|android|ios\b|mobile|canvas)/gi,
  'ffi-interop': /\b(ffi|interop|extern|foreign|bindings?|binder|python|rust\b|c\+\+|jni|header)/gi,
  'testing-diagnostics': /\b(tests?\b|testing|diagnostic|error codes?|E\d{4}|snapshot|golden|lint|warnings?\b|messages?\b)/gi,
  'safety-policy': /\b(safety|unsafe|safe\b|policy|invariant|security|sanitiz|bounds|undefined behavior|crypto|secrets?\b|trust|i[1-9]\b)/gi,
};

const GROUP_TOPIC = {
  syntax: 'syntax', 'syntax-reconciliation': 'syntax', language: 'syntax', semantics: 'syntax',
  markers: 'markers', metaprogramming: 'markers', hooks: 'markers',
  memory: 'ownership-memory', ownership: 'ownership-memory',
  effects: 'effects-authority', authority: 'effects-authority',
  types: 'types-traits', numerics: 'types-traits',
  errors: 'errors',
  concurrency: 'concurrency',
  arrays: 'strings-collections',
  package: 'modules-packages', packaging: 'modules-packages',
  runtime: 'compiler-ir-backend', compiler: 'compiler-ir-backend', performance: 'compiler-ir-backend', architecture: 'compiler-ir-backend', compute: 'compiler-ir-backend',
  build: 'jetpack-nix', ecosystem: 'jetpack-nix', platform: 'jetpack-nix',
  tooling: 'cli-tooling', cli: 'cli-tooling', 'developer-experience': 'cli-tooling', process: 'cli-tooling', project: 'cli-tooling', release: 'cli-tooling', engineering: 'cli-tooling', verdict: 'cli-tooling', acceptance: 'cli-tooling', research: 'cli-tooling',
  'web-ui': 'web-app-db', web: 'web-app-db', gui: 'web-app-db', ui: 'web-app-db', app: 'web-app-db', service: 'web-app-db',
  foreign: 'ffi-interop', ffi: 'ffi-interop',
  diagnostics: 'testing-diagnostics',
  safety: 'safety-policy',
};

// Deterministic: the same text and group always give the same topic.
export function classifyTopic({ title = '', text = '', group = '' } = {}) {
  const score = Object.fromEntries(WHY_TOPICS.map(t => [t, 0]));
  const prior = GROUP_TOPIC[String(group || '').toLowerCase()];
  if (prior) score[prior] += 4;
  for (const topic of WHY_TOPICS) {
    const re = TOPIC_WORDS[topic];
    score[topic] += 3 * (String(title).match(re)?.length || 0);
    score[topic] += Math.min(6, String(text).slice(0, 4000).match(re)?.length || 0);
  }
  let best = prior || 'compiler-ir-backend';
  for (const topic of WHY_TOPICS) if (score[topic] > score[best]) best = topic;
  return best;
}

// ---- personal information --------------------------------------------------------
// The machine matcher knows this host's home, user, mounts and git identity.
// Rulings additionally refuse any home/mount path and any email address, so a
// record written on one machine cannot carry another machine's data.
const GENERIC_PERSONAL = [
  { label: 'home path', re: /(?:\/home|\/Users|\/root)\/[^\s'"`)\]]+/g, replace: '~' },
  { label: 'mount path', re: /\/(?:mnt|media|run\/media)\/[^\s'"`)\]]+/g, replace: '/mnt/volume' },
  { label: 'email address', re: /[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}/g, replace: 'user@example.com' },
];
// The placeholders scrubbing writes are not personal information.
const PLACEHOLDER = /^(?:\/mnt\/volume(?:\/[^\s]*)?|user@example\.com)$/;

export function scrubText(text, matcher = machinePersonalInfo()) {
  if (typeof text !== 'string') return text;
  let out = matcher.replace(text);
  for (const rule of GENERIC_PERSONAL) out = out.replace(rule.re, rule.replace);
  return out;
}

// The offending tokens of every string under `value`, at most `limit`.
export function personalInfoIn(value, matcher = machinePersonalInfo(), limit = 3) {
  const found = [];
  const visit = (node) => {
    if (found.length >= limit) return;
    if (typeof node === 'string') {
      for (const hit of matcher.spans(node)) if (found.length < limit) found.push(hit.token);
      for (const rule of GENERIC_PERSONAL) for (const m of node.matchAll(rule.re)) if (found.length < limit && !PLACEHOLDER.test(m[0])) found.push(m[0]);
    } else if (Array.isArray(node)) node.forEach(visit);
    else if (node && typeof node === 'object') Object.values(node).forEach(visit);
  };
  visit(value);
  return found;
}

// ---- source files -------------------------------------------------------------------
const readText = (file) => { try { return readFileSync(file, 'utf8'); } catch (e) { if (e.code === 'ENOENT') return null; throw e; } };
const statKey = (file) => { try { const s = statSync(file); return `${s.size}:${s.mtimeMs}`; } catch { return '-'; } };

export function readRulings(dataDir) {
  const text = readText(join(dataDir, RULINGS_FILE));
  if (!text) return [];
  const rows = [];
  text.split('\n').forEach((line, i) => {
    if (!line.trim()) return;
    try { rows.push(JSON.parse(line)); }
    catch { fail('E_INVALID', `${RULINGS_FILE} line ${i + 1} is not valid JSON`); }
  });
  return rows;
}

export function readLineage(dataDir) {
  const text = readText(join(dataDir, LINEAGE_FILE));
  if (!text) return { version: 1, decisions: {} };
  let doc;
  try { doc = JSON.parse(text); } catch { fail('E_INVALID', `${LINEAGE_FILE} is not valid JSON`); }
  doc.decisions ||= {};
  return doc;
}

// One entry per line keeps lineage diffs reviewable.
export function formatLineage(doc) {
  const ids = Object.keys(doc.decisions || {}).sort();
  const lines = ids.map((id, i) => `    ${JSON.stringify(id)}: ${JSON.stringify(doc.decisions[id])}${i < ids.length - 1 ? ',' : ''}`);
  return `{\n  "version": 1,\n  "decisions": {\n${lines.join('\n')}${lines.length ? '\n' : ''}  }\n}\n`;
}

const formatRulings = (rows) => rows.map(r => JSON.stringify(r)).join('\n') + (rows.length ? '\n' : '');

// Every ballot (live and archived) with the file it lives in.
function readBallots(dataDir) {
  const out = [];
  const liveText = readText(join(dataDir, 'tower.json'));
  const live = liveText ? JSON.parse(liveText) : { decisions: [], cards: [] };
  for (const d of live.decisions || []) out.push({ d, file: 'tower.json', origin: 'live' });
  const cardNums = new Map((live.cards || []).map(c => [c.id, c.num]));
  const histText = readText(join(dataDir, 'history.json'));
  if (histText) {
    const doc = JSON.parse(histText);
    const kind = (name) => {
      const section = doc[name];
      if (Array.isArray(section)) return [{ rows: section, file: 'history.json' }];
      return (section?.shards || []).map(shard => {
        const file = join(dataDir, 'history', shard.file);
        const text = readFileSync(file, 'utf8');
        if (Buffer.byteLength(text) !== shard.bytes) fail('E_CONFLICT', `history shard ${shard.file} changed while it was read; retry`);
        return { rows: JSON.parse(text)[name] || [], file: `history/${shard.file}` };
      });
    };
    for (const { rows, file } of kind('decisions')) for (const d of rows) out.push({ d, file, origin: 'history' });
    for (const { rows } of kind('cards')) for (const c of rows) if (!cardNums.has(c.id)) cardNums.set(c.id, c.num);
  }
  return { ballots: out, cardNums, liveDecisions: live.decisions || [] };
}

function historyStats(dataDir) {
  const text = readText(join(dataDir, 'history.json'));
  if (!text) return '-';
  try {
    const doc = JSON.parse(text);
    if (doc.layout) return createHash('sha256').update(text).digest('hex');
  } catch { /* fall through */ }
  return statKey(join(dataDir, 'history.json'));
}

// Cheap stamp: file sizes and times. Exact digest: the content that feeds the
// index (live decisions, the history manifest's shard hashes, rulings, lineage).
function sourceStamp(dataDir) {
  return [
    `schema:${SCHEMA}`,
    `live:${statKey(join(dataDir, 'tower.json'))}`,
    `history:${statKey(join(dataDir, 'history.json'))}`,
    `rulings:${statKey(join(dataDir, RULINGS_FILE))}`,
    `lineage:${statKey(join(dataDir, LINEAGE_FILE))}`,
  ].join('|');
}

function sourceDigest(dataDir, liveDecisions = null) {
  if (!liveDecisions) {
    const text = readText(join(dataDir, 'tower.json'));
    liveDecisions = text ? JSON.parse(text).decisions || [] : [];
  }
  return createHash('sha256')
    .update(`schema:${SCHEMA}\n`)
    .update(JSON.stringify(liveDecisions)).update('\n')
    .update(historyStats(dataDir)).update('\n')
    .update(readText(join(dataDir, RULINGS_FILE)) || '').update('\n')
    .update(readText(join(dataDir, LINEAGE_FILE)) || '')
    .digest('hex');
}

// ---- records ------------------------------------------------------------------------
const clip = (s, n) => {
  s = String(s ?? '').replace(/\s+/g, ' ').trim();
  return s.length > n ? `${s.slice(0, n - 1).trimEnd()}…` : s;
};
const dateOf = (v) => (typeof v === 'string' ? v.slice(0, 10) : '');

function ballotStatus(d) {
  if (d.status === 'ratified') return 'current';
  if (d.status === 'rejected') return 'rejected';
  return 'open';
}

function ballotRecord({ d, file, origin }, cardNums, lineage) {
  const options = Array.isArray(d.options) ? d.options : [];
  const chosen = options.find(o => o.key === d.outcome);
  const isVerdict = d.group === 'verdict';
  const ruling = isVerdict || !chosen
    ? [d.outcome, d.comment].filter(Boolean).join(' — ')
    : [`${chosen.key}: ${chosen.name || ''}`.trim(), clip(chosen.detail, 600), d.comment].filter(Boolean).join(' — ');
  const rec = d.recommendation || {};
  const whyParts = [];
  if (d.comment && !ruling.includes(d.comment)) whyParts.push(d.comment);
  if (rec.why && (!d.outcome || d.outcome === (rec.rec || d.rec))) whyParts.push(rec.why);
  whyParts.push(d.gist || '', d.situation || '', d.explainer || '', d.lesson || '');
  const whyNot = Array.isArray(rec.whyNot) ? rec.whyNot : [];
  const rejected = d.outcome && chosen
    ? options.filter(o => o.key !== d.outcome).map(o => ({
      option: `${o.key}: ${o.name || ''}`.trim(),
      why_not: clip(whyNot.find(w => w && w.key === o.key)?.reason || o.detail || '', 400),
    }))
    : [];
  const entry = lineage.decisions[d.id] || {};
  const supersedes = new Set(entry.supersedes || []);
  // A verdict names the decision it replaces in supersededBy.
  if (isVerdict && typeof d.supersededBy === 'string') supersedes.add(d.supersededBy);
  const sources = [`tower:${file}`];
  const num = cardNums.get(d.cardId);
  if (num != null) sources.push(`card:#${num}`);
  for (const r of Array.isArray(d.reports) ? d.reports : []) {
    const where = typeof r === 'string' ? r : r?.path || r?.url || '';
    if (where) sources.push(`report:${where}`);
  }
  return {
    id: d.id, kind: isVerdict ? 'verdict' : 'ballot', origin,
    topic: WHY_TOPICS.includes(entry.topic) ? entry.topic
      : classifyTopic({ title: d.title, text: [d.gist, d.situation, ruling].join(' '), group: d.group }),
    status: ballotStatus(d),
    title: clip(d.title || d.id, 300),
    ruling: clip(ruling, 1500),
    why: clip(whyParts.filter(Boolean).join(' '), 2400),
    rejected,
    supersedes: [...supersedes],
    // Non-verdict supersededBy: the named decision replaced this one.
    supersededByField: !isVerdict && typeof d.supersededBy === 'string' ? d.supersededBy : null,
    lineageSupersededBy: typeof entry.supersededBy === 'string' ? entry.supersededBy : null,
    date: dateOf(d.ratifiedAt) || dateOf(d.created),
    sources,
    recordedBy: d.draftedBy || '',
    via: entry.via || '',
  };
}

function rulingRecord(r) {
  return {
    id: r.id, kind: 'ruling', origin: 'rulings',
    topic: WHY_TOPICS.includes(r.topic) ? r.topic : classifyTopic({ title: r.title, text: r.ruling }),
    status: RULING_STATUSES.includes(r.status) ? r.status : 'current',
    title: clip(r.title, 300), ruling: clip(r.ruling, 1500), why: clip(r.why, 2400),
    rejected: (r.rejected || []).map(x => ({ option: clip(x.option, 300), why_not: clip(x.why_not, 400) })),
    supersedes: [...new Set(r.supersedes || [])],
    supersededByField: null, lineageSupersededBy: null,
    date: dateOf(r.date), sources: r.sources || [], recordedBy: r.recordedBy || '', via: r.via || '',
  };
}

const STATUS_RANK = { current: 0, open: 1, rejected: 2, superseded: 3 };

// Edges, effective status, the newest live successor, and the chain head.
// An edge supersedes its predecessor only once its successor is in force
// (ratified ballot or current ruling): an open proposal replaces nothing.
export function resolveRecords(records) {
  const byId = new Map(records.map(r => [r.id, r]));
  const edges = new Map(); // key -> { successor, predecessor, via }
  const addEdge = (successor, predecessor, via) => {
    if (!byId.has(successor) || !byId.has(predecessor) || successor === predecessor) return;
    edges.set(`${successor}\u0000${predecessor}`, { successor, predecessor, via });
  };
  for (const r of records) {
    for (const p of r.supersedes) addEdge(r.id, p, r.kind === 'verdict' ? 'verdict' : r.via || 'recorded');
    if (r.supersededByField) addEdge(r.supersededByField, r.id, 'tower');
    if (r.lineageSupersededBy) addEdge(r.lineageSupersededBy, r.id, 'lineage');
  }
  const successors = new Map();
  for (const e of edges.values()) {
    if (!successors.has(e.predecessor)) successors.set(e.predecessor, []);
    successors.get(e.predecessor).push(byId.get(e.successor));
  }
  for (const r of records) {
    const live = (successors.get(r.id) || []).filter(s => s.status === 'current')
      .sort((a, b) => (b.date || '').localeCompare(a.date || '') || a.id.localeCompare(b.id));
    r.superseded_by = live[0]?.id || null;
    r.effective_status = r.status === 'rejected' ? 'rejected'
      : r.superseded_by ? 'superseded'
      : r.status;
  }
  for (const r of records) {
    let head = r;
    const seen = new Set([r.id]);
    while (head.superseded_by && !seen.has(head.superseded_by)) {
      seen.add(head.superseded_by);
      head = byId.get(head.superseded_by);
    }
    r.head = head.id;
  }
  return [...edges.values()].sort((a, b) => a.successor.localeCompare(b.successor) || a.predecessor.localeCompare(b.predecessor));
}

// CamelCase words also index as their parts: StringBuilder -> string builder.
function splitTerms(text) {
  const out = new Set();
  for (const m of String(text).matchAll(/#?[A-Za-z][a-z0-9]*(?:[A-Z][a-z0-9]*)+/g)) {
    const parts = m[0].replace(/^#/, '').split(/(?=[A-Z])/).filter(Boolean);
    if (parts.length > 1) out.add(parts.join(' ').toLowerCase());
  }
  return [...out].join(' ');
}

// Every record the index would hold, scrubbed, with effective status and edges.
export function loadRecords(dataDir, matcher = machinePersonalInfo()) {
  const lineage = readLineage(dataDir);
  const { ballots, cardNums, liveDecisions } = readBallots(dataDir);
  const records = [];
  const seen = new Set();
  // A decision present in both files counts once: the live copy wins.
  for (const b of ballots) {
    if (!b.d?.id || seen.has(b.d.id)) continue;
    seen.add(b.d.id);
    records.push(ballotRecord(b, cardNums, lineage));
  }
  for (const r of readRulings(dataDir)) {
    if (!r?.id || seen.has(r.id)) continue;
    seen.add(r.id);
    records.push(rulingRecord(r));
  }
  for (const r of records) {
    for (const key of ['title', 'ruling', 'why']) r[key] = scrubText(r[key], matcher);
    r.rejected = r.rejected.map(x => ({ option: scrubText(x.option, matcher), why_not: scrubText(x.why_not, matcher) }));
    r.sources = r.sources.map(s => scrubText(String(s), matcher));
  }
  const edges = resolveRecords(records);
  records.sort((a, b) => a.id.localeCompare(b.id));
  return { records, edges, liveDecisions };
}

// ---- index ----------------------------------------------------------------------------
const indexPath = (dataDir) => join(dataDir, INDEX_FILE);

function createSchema(db) {
  db.exec(`
    CREATE TABLE meta(key TEXT PRIMARY KEY, value TEXT NOT NULL);
    CREATE TABLE records(
      id TEXT PRIMARY KEY, kind TEXT NOT NULL, origin TEXT NOT NULL, topic TEXT NOT NULL,
      status TEXT NOT NULL, effective_status TEXT NOT NULL, superseded_by TEXT, head TEXT NOT NULL,
      title TEXT NOT NULL, ruling TEXT NOT NULL, why TEXT NOT NULL, date TEXT NOT NULL, recorded_by TEXT NOT NULL);
    CREATE INDEX records_topic ON records(topic, effective_status);
    CREATE INDEX records_head ON records(head);
    CREATE TABLE supersedes_edges(successor TEXT NOT NULL, predecessor TEXT NOT NULL, via TEXT NOT NULL,
      PRIMARY KEY(successor, predecessor));
    CREATE INDEX edges_predecessor ON supersedes_edges(predecessor);
    CREATE TABLE rejected_options(record_id TEXT NOT NULL, ord INTEGER NOT NULL, option TEXT NOT NULL, why_not TEXT NOT NULL,
      PRIMARY KEY(record_id, ord));
    CREATE TABLE sources(record_id TEXT NOT NULL, ord INTEGER NOT NULL, source TEXT NOT NULL, PRIMARY KEY(record_id, ord));
    CREATE VIRTUAL TABLE records_fts USING fts5(rid UNINDEXED, ids, title, topic, ruling, why, rejected, terms,
      tokenize = 'porter unicode61');
  `);
}

// Builds the whole index into a temporary file and renames it into place, so
// a reader only ever opens a complete index.
export function buildIndex(dataDir, { matcher = machinePersonalInfo() } = {}) {
  const started = Date.now();
  const stamp = sourceStamp(dataDir);
  const { records, edges, liveDecisions } = loadRecords(dataDir, matcher);
  const digest = sourceDigest(dataDir, liveDecisions);
  const target = indexPath(dataDir);
  const tmp = `${target}.tmp-${process.pid}`;
  rmSync(tmp, { force: true });
  const db = new DatabaseSync(tmp);
  try {
    db.exec('PRAGMA journal_mode = OFF; PRAGMA synchronous = OFF;');
    createSchema(db);
    db.exec('BEGIN');
    const meta = db.prepare('INSERT INTO meta(key, value) VALUES (?, ?)');
    meta.run('schema', String(SCHEMA));
    meta.run('stamp', stamp);
    meta.run('digest', digest);
    const rec = db.prepare(`INSERT INTO records(id, kind, origin, topic, status, effective_status, superseded_by, head,
      title, ruling, why, date, recorded_by) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)`);
    const fts = db.prepare('INSERT INTO records_fts(rid, ids, title, topic, ruling, why, rejected, terms) VALUES (?,?,?,?,?,?,?,?)');
    const rej = db.prepare('INSERT INTO rejected_options(record_id, ord, option, why_not) VALUES (?,?,?,?)');
    const src = db.prepare('INSERT INTO sources(record_id, ord, source) VALUES (?,?,?)');
    const edge = db.prepare('INSERT INTO supersedes_edges(successor, predecessor, via) VALUES (?,?,?)');
    for (const r of records) {
      rec.run(r.id, r.kind, r.origin, r.topic, r.status, r.effective_status, r.superseded_by, r.head,
        r.title, r.ruling, r.why, r.date, r.recordedBy);
      const rejectedText = r.rejected.map(x => `${x.option} ${x.why_not}`).join(' ');
      fts.run(r.id, `${r.id} ${r.id.replace(/^[A-Z]-/, '').replace(/-/g, '')}`, r.title, r.topic.replace(/-/g, ' '), r.ruling, r.why,
        rejectedText, splitTerms(`${r.title} ${r.ruling} ${r.why} ${rejectedText}`));
      r.rejected.forEach((x, i) => rej.run(r.id, i, x.option, x.why_not));
      r.sources.forEach((s, i) => src.run(r.id, i, s));
    }
    for (const e of edges) edge.run(e.successor, e.predecessor, e.via);
    db.exec('COMMIT');
    db.exec("INSERT INTO records_fts(records_fts) VALUES('optimize')");
  } finally {
    db.close();
  }
  renameSync(tmp, target);
  return { records: records.length, edges: edges.length, ms: Date.now() - started, file: target };
}

function readMeta(file) {
  const db = new DatabaseSync(file, { readOnly: true });
  try { return Object.fromEntries(db.prepare('SELECT key, value FROM meta').all().map(r => [r.key, r.value])); }
  finally { db.close(); }
}

// Returns the index path, building or rebuilding it when its sources changed.
export function ensureIndex(dataDir, { rebuild = false, matcher } = {}) {
  const file = indexPath(dataDir);
  if (!rebuild && existsSync(file)) {
    let meta = null;
    try { meta = readMeta(file); } catch { meta = null; }
    if (meta && meta.schema === String(SCHEMA)) {
      const stamp = sourceStamp(dataDir);
      if (meta.stamp === stamp) return { file, built: null };
      if (meta.digest === sourceDigest(dataDir)) {
        // Only unrelated board fields moved (cards, events): keep the index.
        try {
          const db = new DatabaseSync(file);
          try { db.prepare("UPDATE meta SET value = ? WHERE key = 'stamp'").run(stamp); }
          finally { db.close(); }
        } catch { /* a read-only index still answers correctly */ }
        return { file, built: null };
      }
    }
  }
  const built = withLock(join(dataDir, 'why'), () => buildIndex(dataDir, { matcher }));
  return { file, built };
}

// Refresh after a write, only where an index already exists: a board that
// never asked "why" gets no index file and no extra write cost.
export function refreshIndexIfPresent(dataDir) {
  if (!existsSync(indexPath(dataDir))) return null;
  return ensureIndex(dataDir).built;
}

function openIndex(dataDir, options) {
  const { file } = ensureIndex(dataDir, options);
  return new DatabaseSync(file, { readOnly: true });
}

// ---- queries ----------------------------------------------------------------------------
function ftsQuery(query) {
  const tokens = String(query).toLowerCase().match(/[\p{L}\p{N}_]+/gu) || [];
  if (!tokens.length) return null;
  const quoted = tokens.map(t => `"${t}"`);
  const all = quoted.join(' AND ');
  const joined = tokens.length > 1 ? ` OR "${tokens.join('')}"` : '';
  return {
    // Proximity first: every word within a few words of the others.
    near: tokens.length > 1 ? `NEAR(${quoted.join(' ')}, ${tokens.length + 2})${joined}` : null,
    and: tokens.length > 1 ? `(${all})${joined}` : all,
    or: quoted.join(' OR ') + joined,
  };
}

function rowRecord(db, row, { full = false } = {}) {
  const out = {
    id: row.id, kind: row.kind, topic: row.topic, status: row.effective_status, recordedStatus: row.status,
    supersededBy: row.superseded_by, head: row.head, title: row.title, ruling: row.ruling, why: row.why, date: row.date,
  };
  if (full) {
    out.recordedBy = row.recorded_by;
    out.rejected = db.prepare('SELECT option, why_not FROM rejected_options WHERE record_id = ? ORDER BY ord').all(row.id)
      .map(r => ({ option: r.option, why_not: r.why_not }));
    out.sources = db.prepare('SELECT source FROM sources WHERE record_id = ? ORDER BY ord').all(row.id).map(r => r.source);
    out.supersedes = db.prepare('SELECT predecessor FROM supersedes_edges WHERE successor = ? ORDER BY predecessor').all(row.id).map(r => r.predecessor);
  }
  return out;
}

const getRow = (db, id) => db.prepare('SELECT * FROM records WHERE id = ?').get(id);

// Search groups hits by chain head: a match on an old ruling surfaces the
// ruling that replaced it, and rulings in force always come first.
export function searchWhy(dataDir, query, { topic = null, status = 'all', limit = 10, matcher } = {}) {
  if (topic && !WHY_TOPICS.includes(topic)) fail('E_USAGE', `unknown topic "${topic}" (topics: ${WHY_TOPICS.join(', ')})`);
  if (status && status !== 'all' && !WHY_STATUSES.includes(status)) fail('E_USAGE', `--status must be one of ${[...WHY_STATUSES, 'all'].join(', ')}`);
  limit = Math.max(1, Math.min(200, Number(limit) || 10));
  const db = openIndex(dataDir, { matcher });
  try {
    const q = ftsQuery(query || '');
    const filters = [];
    const args = [];
    if (topic) { filters.push('r.topic = ?'); args.push(topic); }
    if (status && status !== 'all') { filters.push('r.effective_status = ?'); args.push(status); }
    const where = filters.length ? ` AND ${filters.join(' AND ')}` : '';
    let hits = [];
    const exact = String(query || '').trim().toUpperCase();
    const exactRow = exact ? getRow(db, exact) : null;
    if (q) {
      const sql = `SELECT r.*, bm25(records_fts, 0, 10, 6, 2, 4, 1, 1, 3) AS score FROM records_fts
        JOIN records r ON r.id = records_fts.rid WHERE records_fts MATCH ?${where} ORDER BY score LIMIT 2000`;
      // Tier 1: the words near each other; tier 2: all words; tier 3: any word.
      const near = q.near ? db.prepare(sql).all(q.near, ...args).map(h => ({ ...h, tier: 1 })) : [];
      const nearIds = new Set(near.map(h => h.id));
      hits = [...near, ...db.prepare(sql).all(q.and, ...args).filter(h => !nearIds.has(h.id)).map(h => ({ ...h, tier: 2 }))];
      if (!hits.length) hits = db.prepare(sql).all(q.or, ...args).map(h => ({ ...h, tier: 3 }));
    } else if (filters.length) {
      hits = db.prepare(`SELECT r.*, 0 AS score, 2 AS tier FROM records r WHERE 1${where} ORDER BY r.date DESC, r.id LIMIT 2000`).all(...args);
    }
    // A status filter asks for records in that state, so hits stay themselves;
    // otherwise they group under the ruling in force.
    const byStatus = status && status !== 'all';
    if (exactRow && (!byStatus || exactRow.effective_status === status) && (!topic || exactRow.topic === topic))
      hits.unshift({ ...exactRow, score: -1e9, tier: 0 });
    const groups = new Map();
    for (const h of hits) {
      const key = byStatus ? h.id : h.head;
      const g = groups.get(key) || { head: key, score: Infinity, tier: 9, matched: [] };
      if (h.tier < g.tier || (h.tier === g.tier && h.score < g.score)) { g.tier = h.tier; g.score = h.score; }
      if (!g.matched.some(m => m.id === h.id)) g.matched.push(h);
      groups.set(key, g);
    }
    const total = groups.size;
    const ranked = [...groups.values()].map(g => {
      const head = getRow(db, g.head);
      return { ...g, headRow: head };
    }).sort((a, b) => (STATUS_RANK[a.headRow.effective_status] - STATUS_RANK[b.headRow.effective_status])
      || a.tier - b.tier || a.score - b.score || a.head.localeCompare(b.head)).slice(0, limit);
    const chainSize = db.prepare('SELECT COUNT(*) AS n FROM records WHERE head = ? AND id != head');
    const rejectedCount = db.prepare('SELECT COUNT(*) AS n FROM rejected_options WHERE record_id = ?');
    const results = ranked.map(g => ({
      ...rowRecord(db, g.headRow),
      replaced: chainSize.get(g.head).n,
      rejectedCount: rejectedCount.get(g.head).n,
      matched: g.matched.filter(m => m.id !== g.head).slice(0, 5).map(m => ({ id: m.id, status: m.effective_status, title: m.title, date: m.date })),
    }));
    return { query: query || '', topic, status: status || 'all', total, results };
  } finally {
    db.close();
  }
}

// The timeline of one record: the ruling in force, then every predecessor
// back to the original, each with its rationale, rejected options and sources.
export function showWhy(dataDir, id, { matcher } = {}) {
  const db = openIndex(dataDir, { matcher });
  try {
    const row = getRow(db, String(id || '').trim()) || getRow(db, String(id || '').trim().toUpperCase());
    if (!row) fail('E_NOT_FOUND', `no decision or ruling ${id}`);
    const current = getRow(db, row.head);
    const predecessors = db.prepare('SELECT predecessor FROM supersedes_edges WHERE successor = ? ORDER BY predecessor');
    const timeline = [];
    const seen = new Set();
    const walk = (r, depth) => {
      if (seen.has(r.id)) return;
      seen.add(r.id);
      timeline.push({ ...rowRecord(db, r, { full: true }), depth });
      for (const p of predecessors.all(r.id)) {
        const pr = getRow(db, p.predecessor);
        if (pr) walk(pr, depth + 1);
      }
    };
    walk(current, 0);
    // Oldest first after the current ruling: current, then revisions, then the original.
    const [head, ...rest] = timeline;
    rest.sort((a, b) => (b.date || '').localeCompare(a.date || '') || a.id.localeCompare(b.id));
    const successors = db.prepare('SELECT successor FROM supersedes_edges WHERE predecessor = ? ORDER BY successor').all(row.id).map(r => r.successor);
    return { id: row.id, requested: rowRecord(db, row, { full: true }), current: head, history: rest, successors };
  } finally {
    db.close();
  }
}

export function topicsWhy(dataDir, { matcher } = {}) {
  const db = openIndex(dataDir, { matcher });
  try {
    const rows = db.prepare('SELECT topic, effective_status AS status, COUNT(*) AS n FROM records GROUP BY topic, effective_status').all();
    const topics = WHY_TOPICS.map(topic => {
      const counts = Object.fromEntries(WHY_STATUSES.map(s => [s, 0]));
      for (const r of rows) if (r.topic === topic) counts[r.status] = r.n;
      return { topic, total: Object.values(counts).reduce((a, b) => a + b, 0), ...counts };
    });
    return { topics, records: topics.reduce((n, t) => n + t.total, 0) };
  } finally {
    db.close();
  }
}

// ---- writes ------------------------------------------------------------------------------
const norm = (s) => String(s ?? '').toLowerCase().replace(/[^\p{L}\p{N}#]+/gu, ' ').trim();
export const rulingKey = (r) => `${norm(r.topic)}|${norm(r.title)}|${norm(r.ruling)}`;

function rulingId(r) {
  const slug = norm(r.title).replace(/#/g, '').split(' ').filter(Boolean).slice(0, 4).join('-').toUpperCase() || 'RULING';
  const hash = createHash('sha256').update(rulingKey(r)).digest('hex').slice(0, 6).toUpperCase();
  return `R-${slug.slice(0, 40)}-${hash}`;
}

// Every ID Tower knows: ballots (live + archive) and rulings.
export function knownIds(dataDir) {
  const ids = new Set(readBallots(dataDir).ballots.map(b => b.d?.id).filter(Boolean));
  for (const r of readRulings(dataDir)) ids.add(r.id);
  return ids;
}

function parseRejected(list) {
  return (Array.isArray(list) ? list : list == null ? [] : [list]).map(item => {
    if (item && typeof item === 'object') return { option: String(item.option || '').trim(), why_not: String(item.why_not || item.whyNot || '').trim() };
    const [option, ...why] = String(item).split('::');
    return { option: option.trim(), why_not: why.join('::').trim() };
  });
}

const asList = (v) => (Array.isArray(v) ? v : v == null || v === '' ? [] : [v]).flatMap(x => String(x).split(',')).map(x => x.trim()).filter(Boolean);

// Validates one ruling and returns the row to store (without the id check
// against existing rows; recordRulings does that under the lock).
export function normalizeRuling(input, { matcher = machinePersonalInfo(), date = new Date().toISOString().slice(0, 10) } = {}) {
  const row = {
    topic: String(input.topic || '').trim(),
    status: String(input.status || 'current').trim(),
    title: String(input.title || '').trim(),
    ruling: String(input.ruling || '').trim(),
    why: String(input.why || '').trim(),
    rejected: parseRejected(input.rejected),
    supersedes: asList(input.supersedes),
    date: String(input.date || date).trim(),
    sources: asList(input.source ?? input.sources),
    recordedBy: String(input.by ?? input.recordedBy ?? '').trim(),
  };
  if (input.via) row.via = String(input.via);
  if (!WHY_TOPICS.includes(row.topic)) fail('E_INVALID', `--topic must be one of: ${WHY_TOPICS.join(', ')}`);
  if (!RULING_STATUSES.includes(row.status)) fail('E_INVALID', `--status must be one of: ${RULING_STATUSES.join(', ')}`);
  for (const key of ['title', 'ruling', 'why']) if (!row[key]) fail('E_INVALID', `a ruling needs --${key}`);
  if (!row.recordedBy) fail('E_INVALID', 'a ruling needs --by');
  if (!/^\d{4}-\d{2}-\d{2}$/.test(row.date)) fail('E_INVALID', `--date must be YYYY-MM-DD (got "${row.date}")`);
  if (row.rejected.some(x => !x.option || !x.why_not)) fail('E_INVALID', '--rejected takes "option :: why not", both parts non-empty');
  const leaked = personalInfoIn(row, matcher);
  if (leaked.length) {
    fail('E_PERSONAL_INFO', `this ruling carries personal or machine information, which the decision history refuses: ${leaked.map(t => JSON.stringify(t)).join(', ')}. `
      + 'Write $HOME, $USER, user@devhost or a repo-relative path instead.');
  }
  return row;
}

// Appends rulings (deduplicated) to rulings.jsonl. Returns one result per input.
export function recordRulings(dataDir, inputs, { matcher = machinePersonalInfo(), date } = {}) {
  const rows = (Array.isArray(inputs) ? inputs : [inputs]).map(input => normalizeRuling(input, { matcher, date }));
  const results = withLock(join(dataDir, 'why'), () => {
    const existing = readRulings(dataDir);
    const byKey = new Map(existing.map(r => [rulingKey(r), r]));
    const ids = knownIds(dataDir);
    const out = [];
    const added = [];
    for (const row of rows) {
      const dup = byKey.get(rulingKey(row));
      if (dup) { out.push({ id: dup.id, duplicate: true }); continue; }
      for (const s of row.supersedes) if (!ids.has(s)) fail('E_NOT_FOUND', `--supersedes ${s}: no decision or ruling with that ID`);
      const id = rulingId(row);
      const stored = { id, ...row };
      byKey.set(rulingKey(row), stored);
      ids.add(id);
      added.push(stored);
      out.push({ id, duplicate: false });
    }
    if (added.length) writeTextAtomic(join(dataDir, RULINGS_FILE), formatRulings([...existing, ...added]));
    return out;
  });
  const built = results.some(r => !r.duplicate) ? refreshIndexIfPresent(dataDir) : null;
  return { results, indexed: built };
}

// Refuses a bad --topic or --supersedes before any write happens.
export function checkLineage(dataDir, id, { topic, supersedes } = {}) {
  if (topic === true || supersedes === true) fail('E_USAGE', `${topic === true ? '--topic' : '--supersedes'} needs a value`);
  if (topic != null && topic !== '' && !WHY_TOPICS.includes(topic)) fail('E_INVALID', `--topic must be one of: ${WHY_TOPICS.join(', ')}`);
  const list = supersedes == null ? [] : asList(supersedes);
  if (id && list.includes(id)) fail('E_INVALID', `${id} cannot supersede itself`);
  if (list.length) {
    const ids = knownIds(dataDir);
    for (const s of list) if (!ids.has(s)) fail('E_NOT_FOUND', `--supersedes ${s}: no decision or ruling with that ID`);
  }
  return list;
}

// Sets a ballot's topic and/or supersession edges in lineage.json.
export function updateLineage(dataDir, id, { topic, supersedes, via = 'recorded' } = {}, { validate = true } = {}) {
  const list = validate ? checkLineage(dataDir, id, { topic, supersedes }) : supersedes == null ? [] : asList(supersedes);
  return withLock(join(dataDir, 'why'), () => {
    const doc = readLineage(dataDir);
    const entry = { ...(doc.decisions[id] || {}) };
    if (topic) entry.topic = topic;
    if (list.length) {
      entry.supersedes = [...new Set([...(entry.supersedes || []), ...list])].sort();
      entry.via = via;
    }
    doc.decisions[id] = entry;
    writeTextAtomic(join(dataDir, LINEAGE_FILE), formatLineage(doc));
    return entry;
  });
}

// After a ballot is ratified, mark each decision it supersedes with
// supersededBy in lineage.json, then refresh an existing index (unless the
// caller leaves that to the next query). A ballot with no lineage entry
// writes nothing.
export function markRatified(dataDir, decision, { refresh = true } = {}) {
  if (!decision?.id) return null;
  const changed = withLock(join(dataDir, 'why'), () => {
    if (!existsSync(join(dataDir, LINEAGE_FILE))) return false;
    const doc = readLineage(dataDir);
    const entry = doc.decisions[decision.id];
    if (!entry?.supersedes?.length) return false;
    const before = JSON.stringify(doc.decisions);
    for (const p of entry.supersedes) doc.decisions[p] = { ...(doc.decisions[p] || {}), supersededBy: decision.id };
    if (JSON.stringify(doc.decisions) === before) return false;
    writeTextAtomic(join(dataDir, LINEAGE_FILE), formatLineage(doc));
    return true;
  });
  const built = refresh ? refreshIndexIfPresent(dataDir) : null;
  return { lineage: changed, indexed: built };
}

// ---- text output -----------------------------------------------------------------------------
const wrap = (text, indent, width = 100) => {
  const words = String(text || '').split(/\s+/).filter(Boolean);
  const lines = [];
  let line = '';
  for (const w of words) {
    if (line && line.length + w.length + 1 > width - indent.length) { lines.push(line); line = w; }
    else line = line ? `${line} ${w}` : w;
  }
  if (line) lines.push(line);
  return lines.map(l => indent + l).join('\n');
};

const statusTag = (s) => `[${s}]`;

export function formatSearch(res) {
  if (!res.results.length) return `no rulings match "${res.query}"${res.topic ? ` in ${res.topic}` : ''}`;
  const out = [`${res.total} ruling chain${res.total === 1 ? '' : 's'} match "${res.query}"${res.results.length < res.total ? ` (showing ${res.results.length})` : ''}`];
  for (const r of res.results) {
    out.push('', `${r.id}  ${statusTag(r.status)}  ${r.topic}  ${r.date}`);
    out.push(wrap(r.title, '  '));
    out.push(wrap(`Ruling: ${clip(r.ruling, 300)}`, '  '));
    if (r.why) out.push(wrap(`Why: ${clip(r.why, 260)}`, '  '));
    const notes = [];
    if (r.replaced) notes.push(`replaced ${r.replaced} earlier ruling${r.replaced === 1 ? '' : 's'}`);
    if (r.rejectedCount) notes.push(`${r.rejectedCount} rejected alternative${r.rejectedCount === 1 ? '' : 's'}`);
    if (r.matched.length) notes.push(`matched ${r.matched.map(m => `${m.id} (${m.status})`).join(', ')}`);
    if (notes.length) out.push(wrap(notes.join(' · '), '  '));
  }
  out.push('', 'tower why show <ID> prints the full timeline.');
  return out.join('\n');
}

function formatEntry(r, label) {
  const out = [`${label}: ${r.id}  ${statusTag(r.status)}  ${r.topic}  ${r.date}${r.recordedBy ? `  by ${r.recordedBy}` : ''}`];
  out.push(wrap(r.title, '  '));
  out.push(wrap(`Ruling: ${r.ruling}`, '  '));
  if (r.why) out.push(wrap(`Why: ${clip(r.why, 900)}`, '  '));
  if (r.rejected?.length) {
    out.push('  Rejected alternatives:');
    for (const x of r.rejected) out.push(wrap(`- ${x.option}${x.why_not ? ` — ${x.why_not}` : ''}`, '    '));
  }
  if (r.sources?.length) out.push(wrap(`Sources: ${r.sources.join(', ')}`, '  '));
  return out.join('\n');
}

export function formatShow(res) {
  const out = [];
  if (res.requested.id !== res.current.id) out.push(`${res.requested.id} is ${res.requested.status}; the ruling in force is ${res.current.id}.`, '');
  out.push(formatEntry(res.current, res.current.status === 'current' ? 'Current' : res.current.status === 'open' ? 'Open' : 'Latest'));
  res.history.forEach((r, i) => {
    out.push('', formatEntry(r, i === res.history.length - 1 ? 'Original' : 'Earlier'));
  });
  if (!res.history.length) out.push('', 'No earlier rulings.');
  return out.join('\n');
}

export function formatTopics(res) {
  const pad = Math.max(...res.topics.map(t => t.topic.length));
  return [`${res.records} records`, ...res.topics.map(t =>
    `${t.topic.padEnd(pad)}  ${String(t.total).padStart(5)}  current ${t.current}  superseded ${t.superseded}  rejected ${t.rejected}  open ${t.open}`)].join('\n');
}
