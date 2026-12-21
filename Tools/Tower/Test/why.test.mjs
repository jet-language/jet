// Decision history (App/why.mjs): the SQLite/FTS5 index over ballots and
// rulings, supersession chains, `tower why`, and the /api/why/* routes.
import { test, after } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { tmpdir } from 'node:os';
import { fileURLToPath } from 'node:url';
import { openStore, empty } from '../App/store.mjs';
import { configFile, readJSON, writeJSON } from '../App/paths.mjs';
import { personalInfoMatcher, personalInfoRules } from '../App/personal-info.mjs';
import { serve } from '../App/server.mjs';
import * as why from '../App/why.mjs';
import { backfill, mineLineage, verdictOf } from '../App/why-backfill.mjs';

const TOWER = join(dirname(fileURLToPath(import.meta.url)), '..', 'tower.mjs');
const roots = [];
after(() => { for (const root of roots) rmSync(root, { recursive: true, force: true }); });

// A fake machine: its home, user and host must never reach a record.
const matcher = personalInfoMatcher(personalInfoRules({ home: '/home/alice', user: 'alice', host: 'alicebox', mounts: ['/mnt/vault'] }));

const option = (key, name, detail) => ({ key, name, detail });
const ballot = (id, cardId, fields) => ({
  id, cardId, group: 'language', status: 'ratified', draft: false, created: '2026-01-01T00:00:00Z',
  options: [], recommendation: { rec: 'A', why: '', whyNot: [] }, ...fields,
});

// A board with two cards, a string-design chain, a verdict, an open ballot
// and a rejected one.
function fixture() {
  const root = mkdtempSync(join(tmpdir(), 'tower-why-'));
  roots.push(root);
  const dir = join(root, '.tower');
  mkdirSync(dir, { recursive: true });
  writeJSON(join(dir, 'tower.json'), empty('Why'));
  writeJSON(configFile(dir), { project: 'Why' });
  const store = openStore(dir);
  store.mutate((s) => { s.cards.push({ id: 'c1', num: 1, title: 'Text', phase: 'done', criteria: [] }, { id: 'c2', num: 2, title: 'Errors', phase: 'done', criteria: [] }); });
  const state = readJSON(join(dir, 'tower.json'));
  state.decisions.push(
    ballot('D-TEXT-FIXED1', 'c1', {
      title: 'Text type shape', outcome: 'A', ratifiedAt: '2026-06-01T00:00:00Z',
      gist: 'Pick the text types: a fixed String plus a growable buffer, or one String.',
      options: [option('A', 'Fixed String plus a separate StringBuffer', 'Two types: frozen text and a builder.'),
        option('B', 'One growable String', 'A single type that grows in place.')],
      recommendation: { rec: 'A', why: 'Frozen text is simpler to share.', whyNot: [{ key: 'B', reason: 'Growth costs every reader.' }] },
    }),
    ballot('D-STRING-ONE1', 'c1', {
      title: 'One String: flat storage and efficient growth', outcome: 'A', ratifiedAt: '2026-11-29T00:00:00Z',
      gist: 'One String, no builder: interpolation and += cover building text.',
      options: [option('A', 'One String, no builder', 'Short text inline, shared flat storage, cheap appends.'),
        option('B', 'Keep a separate string builder', 'A StringBuilder type for appends.')],
      recommendation: { rec: 'A', why: 'Two text types for one job split every API.', whyNot: [{ key: 'B', reason: 'Two types for one job; every API must pick one.' }] },
    }),
    ballot('D-OLD-ERR1', 'c2', {
      title: 'Error values carry a code', outcome: 'A', ratifiedAt: '2026-03-01T00:00:00Z',
      options: [option('A', 'Numeric codes', 'Errors are integers.')],
    }),
    { id: 'D-VERDICT-2-1', cardId: 'c2', group: 'verdict', status: 'ratified', title: 'Errors are typed values',
      outcome: 'Errors are typed enum values, not numeric codes.', supersededBy: 'D-OLD-ERR1', ratifiedAt: '2026-04-01T00:00:00Z', created: '2026-04-01T00:00:00Z' },
    ballot('D-ERR-OPEN1', 'c2', { title: 'Error payload size', status: 'open', outcome: null }),
    ballot('D-ERR-REJ1', 'c2', { title: 'Exceptions for errors', status: 'rejected', draft: true, outcome: null }),
  );
  writeJSON(join(dir, 'tower.json'), state);
  return { root, dir, store };
}

const cli = (dir, ...args) => {
  const r = spawnSync(process.execPath, [TOWER, ...args, '--data', dir], { encoding: 'utf8' });
  let json = null;
  try { json = JSON.parse(r.stdout); } catch { /* human output */ }
  return { status: r.status, stdout: r.stdout, stderr: r.stderr, json };
};

test('index: every ballot is one record; verdict supersededBy is an edge', () => {
  const { dir } = fixture();
  const built = why.buildIndex(dir, { matcher });
  assert.equal(built.records, 6);
  assert.equal(built.edges, 1);
  assert.ok(built.ms < 3000, `index build took ${built.ms} ms`);
  const old = why.showWhy(dir, 'D-OLD-ERR1', { matcher });
  assert.equal(old.requested.status, 'superseded');
  assert.equal(old.requested.supersededBy, 'D-VERDICT-2-1');
  assert.equal(old.current.id, 'D-VERDICT-2-1');
  assert.equal(why.topicsWhy(dir, { matcher }).records, 6);
  const rejected = why.searchWhy(dir, 'exceptions', { matcher });
  assert.equal(rejected.results[0].id, 'D-ERR-REJ1');
  assert.equal(rejected.results[0].status, 'rejected');
});

test('supersession chain: lineage edge, FTS ranks the ruling in force first', () => {
  const { dir } = fixture();
  why.updateLineage(dir, 'D-STRING-ONE1', { topic: 'strings-collections', supersedes: 'D-TEXT-FIXED1', via: 'curated' });
  const res = why.searchWhy(dir, 'string builder', { matcher });
  assert.equal(res.results[0].id, 'D-STRING-ONE1');
  assert.equal(res.results[0].status, 'current');
  assert.equal(res.results[0].topic, 'strings-collections');
  assert.equal(res.results[0].replaced, 1);
  // The old ruling matches too, but it groups under the chain head.
  assert.ok(!res.results.some(r => r.id === 'D-TEXT-FIXED1'));
  const shown = why.showWhy(dir, 'D-TEXT-FIXED1', { matcher });
  assert.equal(shown.current.id, 'D-STRING-ONE1');
  assert.deepEqual(shown.history.map(r => r.id), ['D-TEXT-FIXED1']);
  assert.equal(shown.requested.status, 'superseded');
  assert.deepEqual(shown.current.rejected, [{ option: 'B: Keep a separate string builder', why_not: 'Two types for one job; every API must pick one.' }]);
  assert.deepEqual(shown.history[0].rejected.map(r => r.option), ['B: One growable String']);
  assert.ok(shown.current.sources.includes('card:#1'));
  // Exact id lookups rank first whatever the text says.
  assert.equal(why.searchWhy(dir, 'd-old-err1', { matcher }).results[0].id, 'D-VERDICT-2-1');
});

test('an open successor supersedes nothing until it is ratified', () => {
  const { dir } = fixture();
  why.updateLineage(dir, 'D-ERR-OPEN1', { supersedes: 'D-VERDICT-2-1' });
  assert.equal(why.showWhy(dir, 'D-VERDICT-2-1', { matcher }).requested.status, 'current');
  // Ratify it on the board: the next query sees the new chain without an explicit rebuild.
  const state = readJSON(join(dir, 'tower.json'));
  Object.assign(state.decisions.find(d => d.id === 'D-ERR-OPEN1'), { status: 'ratified', outcome: 'Small payloads', ratifiedAt: '2026-05-01T00:00:00Z' });
  writeJSON(join(dir, 'tower.json'), state);
  const marked = why.markRatified(dir, state.decisions.find(d => d.id === 'D-ERR-OPEN1'));
  assert.equal(marked.lineage, true);
  assert.equal(why.readLineage(dir).decisions['D-VERDICT-2-1'].supersededBy, 'D-ERR-OPEN1');
  const shown = why.showWhy(dir, 'D-OLD-ERR1', { matcher });
  assert.equal(shown.current.id, 'D-ERR-OPEN1');
  assert.deepEqual(shown.history.map(r => r.id), ['D-VERDICT-2-1', 'D-OLD-ERR1'], 'newest predecessor first, the original last');
  // A ballot without lineage writes nothing at ratify.
  assert.equal(why.markRatified(dir, { id: 'D-OLD-ERR1' }).lineage, false);
});

test('recordRulings: dedup, chains through rulings, refuses bad input', () => {
  const { dir } = fixture();
  why.ensureIndex(dir, { matcher });
  const ruling = {
    topic: 'strings-collections', title: 'No string builder type', ruling: 'Build text with interpolation and +=.',
    why: 'One String grows cheaply.', rejected: ['StringBuilder :: a second text type'], supersedes: 'D-STRING-ONE1',
    sources: ['card:#1'], by: 'agent', date: '2026-12-01',
  };
  const first = why.recordRulings(dir, [ruling], { matcher });
  assert.equal(first.results[0].duplicate, false);
  assert.match(first.results[0].id, /^R-NO-STRING-BUILDER-TYPE-[0-9A-F]{6}$/);
  assert.ok(first.indexed, 'an existing index refreshes after a write');
  const again = why.recordRulings(dir, [{ ...ruling, title: '  No String-Builder type ', why: 'other words' }], { matcher });
  assert.deepEqual(again.results, [{ id: first.results[0].id, duplicate: true }]);
  assert.equal(why.readRulings(dir).length, 1);
  const res = why.searchWhy(dir, 'string builder', { matcher });
  assert.equal(res.results[0].id, first.results[0].id);
  assert.equal(res.results[0].kind, 'ruling');
  const shown = why.showWhy(dir, first.results[0].id, { matcher });
  assert.deepEqual(shown.current.rejected, [{ option: 'StringBuilder', why_not: 'a second text type' }]);
  assert.deepEqual(shown.history.map(r => r.id), ['D-STRING-ONE1']);
  assert.equal(why.showWhy(dir, 'D-STRING-ONE1', { matcher }).requested.status, 'superseded');

  const code = (fn) => { try { fn(); return null; } catch (e) { return e.code; } };
  assert.equal(code(() => why.recordRulings(dir, [{ ...ruling, title: 'x', supersedes: 'D-NOPE1' }], { matcher })), 'E_NOT_FOUND');
  assert.equal(code(() => why.recordRulings(dir, [{ ...ruling, topic: 'weather' }], { matcher })), 'E_INVALID');
  assert.equal(code(() => why.recordRulings(dir, [{ ...ruling, why: '' }], { matcher })), 'E_INVALID');
  assert.equal(code(() => why.recordRulings(dir, [{ ...ruling, rejected: ['no reason given'] }], { matcher })), 'E_INVALID');
  assert.equal(why.readRulings(dir).length, 1, 'refused rulings write nothing');
});

test('personal or machine information never enters a ruling', () => {
  const { dir } = fixture();
  const base = { topic: 'cli-tooling', title: 'Paths in rulings', ruling: 'Use repo paths.', why: 'Portable.', by: 'agent' };
  const leaks = [
    { why: 'Seen in /home/alice/notes.txt' },
    { ruling: 'Built on alicebox overnight.' },
    { sources: ['/mnt/vault/logs/run.txt'] },
    { why: 'Ask alice about it.' },
    { why: 'Mail owner@example.org for details.' },
    { rejected: ['Absolute paths :: they leak /Users/bob/project'] },
    { why: 'Scratch lives under /media/disk/scratch.' },
  ];
  for (const leak of leaks) {
    assert.throws(() => why.recordRulings(dir, [{ ...base, ...leak }], { matcher }), (e) => e.code === 'E_PERSONAL_INFO', JSON.stringify(leak));
  }
  assert.equal(existsSync(join(dir, why.RULINGS_FILE)), false);
  // Placeholders pass.
  assert.equal(why.recordRulings(dir, [{ ...base, why: 'Write $HOME/notes or user@devhost instead.' }], { matcher }).results[0].duplicate, false);
  // Ballot text is scrubbed in the index, never stored raw.
  const state = readJSON(join(dir, 'tower.json'));
  state.decisions.find(d => d.id === 'D-OLD-ERR1').comment = 'checked on alicebox in /home/alice/jet';
  writeJSON(join(dir, 'tower.json'), state);
  const shown = why.showWhy(dir, 'D-OLD-ERR1', { matcher });
  const text = JSON.stringify(shown);
  assert.doesNotMatch(text, /alice/i);
  assert.match(text, /devhost/);
});

test('tower why CLI: record, search, show, topics, index, decision lineage flags', () => {
  const { dir } = fixture();
  const recorded = cli(dir, 'why', 'record', '--topic', 'markers', '--title', 'Markers carry their sigil',
    '--ruling', 'Declare markers as #Name: struct.', '--why', 'One spelling at use and declaration.',
    '--rejected', '#[A, B] lists :: a second list syntax', '--rejected', 'Bare names :: ambiguous with types',
    '--source', 'git:abc1234', '--by', 'agent', '--date', '2026-12-04', '--json');
  assert.equal(recorded.status, 0, recorded.stderr + recorded.stdout);
  assert.equal(recorded.json.duplicate, false);
  const id = recorded.json.id;
  const dup = cli(dir, 'why', 'record', '--topic', 'markers', '--title', 'Markers carry their sigil',
    '--ruling', 'Declare markers as #Name: struct.', '--why', 'Repeated.', '--by', 'agent');
  assert.equal(dup.status, 0);
  assert.match(dup.stdout, new RegExp(`duplicate of ${id}`));

  const leak = cli(dir, 'why', 'record', '--topic', 'markers', '--title', 'Leak', '--ruling', 'r',
    '--why', 'see /home/someone/x.txt', '--by', 'agent', '--json');
  assert.notEqual(leak.status, 0);
  assert.equal(leak.json.error.code, 'E_PERSONAL_INFO');

  const found = cli(dir, 'why', '#Name', '--json');
  assert.equal(found.status, 0, found.stderr);
  assert.equal(found.json.results[0].id, id);
  const human = cli(dir, 'why', 'string', 'builder');
  assert.equal(human.status, 0, human.stderr);
  assert.match(human.stdout, /D-STRING-ONE1 {2}\[current\]/);

  const shown = cli(dir, 'why', 'show', id);
  assert.equal(shown.status, 0, shown.stderr);
  assert.match(shown.stdout, /Rejected alternatives:/);
  assert.match(shown.stdout, /#\[A, B\] lists — a second list syntax/);
  assert.equal(cli(dir, 'why', 'show', 'D-NOPE', '--json').json.error.code, 'E_NOT_FOUND');

  const topics = cli(dir, 'why', 'topics', '--json');
  assert.equal(topics.json.records, 7);
  assert.equal(topics.json.topics.find(t => t.topic === 'markers').current, 1);
  assert.equal(cli(dir, 'why', 'x', '--topic', 'weather', '--json').json.error.code, 'E_USAGE');

  const rebuilt = cli(dir, 'why', 'index', '--rebuild', '--json');
  assert.equal(rebuilt.json.rebuilt, true);
  assert.equal(rebuilt.json.records, 7);
  assert.equal(cli(dir, 'why', 'index', '--json').json.rebuilt, false);

  // decision update --supersedes on a ratified ballot: lineage + supersededBy mark, ballot untouched.
  const revBefore = readJSON(join(dir, 'tower.json')).meta.rev;
  const linked = cli(dir, 'decision', 'update', 'D-STRING-ONE1', '--supersedes', 'D-TEXT-FIXED1', '--topic', 'strings-collections', '--by', 'agent', '--json');
  assert.equal(linked.status, 0, linked.stderr + linked.stdout);
  assert.equal(readJSON(join(dir, 'tower.json')).meta.rev, revBefore, 'lineage-only updates leave tower.json alone');
  const lineage = why.readLineage(dir).decisions;
  assert.deepEqual(lineage['D-STRING-ONE1'], { topic: 'strings-collections', supersedes: ['D-TEXT-FIXED1'], via: 'recorded' });
  assert.equal(lineage['D-TEXT-FIXED1'].supersededBy, 'D-STRING-ONE1');
  const after = cli(dir, 'why', 'show', 'D-TEXT-FIXED1', '--json');
  assert.equal(after.json.current.id, 'D-STRING-ONE1');
  const bad = cli(dir, 'decision', 'update', 'D-STRING-ONE1', '--supersedes', 'D-NOPE9', '--by', 'agent', '--json');
  assert.equal(bad.json.error.code, 'E_NOT_FOUND');
  assert.equal(cli(dir, 'decision', 'update', 'D-STRING-ONE1', '--topic', 'weather', '--by', 'agent', '--json').json.error.code, 'E_INVALID');

  // The index is local: `tower init` ignores it, as does Tower's own board.
  const fresh = mkdtempSync(join(tmpdir(), 'tower-why-init-'));
  roots.push(fresh);
  assert.equal(spawnSync(process.execPath, [TOWER, 'init', '--name', 'Why Init'], { cwd: fresh, encoding: 'utf8' }).status, 0);
  for (const file of [join(fresh, '.tower', '.gitignore'), join(dirname(TOWER), '.tower', '.gitignore')]) {
    const ignores = readFileSync(file, 'utf8').split(/\r?\n/);
    assert.ok(ignores.includes('why.sqlite') && ignores.includes('why.sqlite.tmp-*'), file);
  }
});

test('HTTP: /api/why/search, /api/why/topics, /api/why/item/:id', async () => {
  const { dir, store } = fixture();
  why.updateLineage(dir, 'D-STRING-ONE1', { supersedes: 'D-TEXT-FIXED1' });
  const PORT = 17967;
  const server = serve(store, PORT, false);
  try {
    await new Promise(resolve => server.listening ? resolve() : server.once('listening', resolve));
    const get = async (path) => { const r = await fetch(`http://localhost:${PORT}${path}`); return { status: r.status, json: await r.json() }; };
    const search = await get('/api/why/search?q=string%20builder');
    assert.equal(search.status, 200);
    assert.equal(search.json.results[0].id, 'D-STRING-ONE1');
    assert.equal(search.json.results[0].status, 'current');
    const filtered = await get('/api/why/search?q=errors&status=superseded');
    assert.deepEqual(filtered.json.results.map(r => r.id), ['D-OLD-ERR1']);
    const topics = await get('/api/why/topics');
    assert.equal(topics.status, 200);
    assert.equal(topics.json.records, 6);
    const item = await get('/api/why/item/D-TEXT-FIXED1');
    assert.equal(item.status, 200);
    assert.equal(item.json.current.id, 'D-STRING-ONE1');
    assert.deepEqual(item.json.history.map(r => r.id), ['D-TEXT-FIXED1']);
    assert.equal((await get('/api/why/item/D-NOPE')).status, 404);
    const bad = await get('/api/why/search?q=x&topic=weather');
    assert.equal(bad.status, 400);
    assert.equal(bad.json.error, 'E_USAGE');
  } finally {
    await new Promise(resolve => server.close(resolve));
  }
});

test('backfill lineage: stated supersessions only, never negated, partial or out of order', () => {
  const b = (id, date, ruling, status = 'current') => ({ kind: 'ballot', id, status, date, ruling, why: '' });
  const records = [
    b('D-A1', '2026-01-01', 'Old form.'),
    b('D-B1', '2026-02-01', 'A: New form. Supersedes D-A1 entirely.'),
    b('D-C1', '2026-02-02', 'It does not replace D-A1.'),
    b('D-D1', '2026-02-03', "It supersedes D-A1's prototype only."),
    b('D-P1', '2026-01-01', 'Old spelling.'),
    b('D-G1', '2026-03-01', 'D-P1 was retired in favor of this.'),
    b('D-Q1', '2026-01-01', 'Superseded by D-R1.'),
    b('D-R1', '2026-04-01', 'The newer rule.'),
    b('D-OPEN1', '2026-05-01', 'Supersedes D-P1.', 'open'),
    b('D-EARLY1', '2025-12-01', 'Replaces D-A1.'),
  ];
  const pairs = (edges) => edges.map(e => `${e.successor}<-${e.predecessor}`);
  assert.deepEqual(pairs(mineLineage(records, [])), ['D-B1<-D-A1', 'D-G1<-D-P1', 'D-R1<-D-Q1']);
  assert.deepEqual(pairs(mineLineage(records, [{ successor: 'D-B1', predecessor: 'D-A1' }])), ['D-G1<-D-P1', 'D-R1<-D-Q1']);
});

test('backfill verdicts: a Verdict heading or a paragraph that opens with Verdict', () => {
  const doc = '# R\n\nIntro.\n\n## Claim verdict table\n\n| a |\n\n## Verdict\n\nHolds within limits. Build may start after:\n\n- one\n- two\n\n## Next\n';
  assert.deepEqual(verdictOf(doc), { verdict: 'Holds within limits. Build may start after:\n- one\n- two', line: 9 });
  const prose = 'The result and its\nverdict. The shapes come from:\n\n- x\n';
  assert.equal(verdictOf(prose), null);
  assert.equal(verdictOf(`${prose}\n**Verdict:** fails.\n`).verdict, '**Verdict:** fails.');
});

test('backfill: dry run writes nothing; --write records once; bad input writes nothing', () => {
  const { root, dir } = fixture();
  const repo = join(root, 'repo');
  mkdirSync(join(repo, 'Docs', 'Audits'), { recursive: true });
  writeFileSync(join(repo, 'Docs', 'Audits', '2026-12-01-string-review.md'),
    '# One String review\n\nThis reviews D-STRING-ONE1 before the build.\n\n## Verdict\n\nHolds: one String covers building text.\n');
  const curatedFile = join(root, 'curated.json');
  const ruling = { topic: 'strings-collections', status: 'current', date: '2026-12-02', title: 'No string builder type',
    ruling: 'Text is built with interpolation and +=; there is no builder type.', why: 'One text type.', sources: ['chat:2026-12-02'] };
  writeFileSync(curatedFile, JSON.stringify({ rulings: [ruling], edges: [{ successor: 'D-STRING-ONE1', predecessor: 'D-TEXT-FIXED1' }] }));
  const opts = { data: dir, repo, curated: curatedFile, only: new Set(['curated', 'lineage', 'docs']), matcher };

  const dry = backfill(opts);
  assert.equal(dry.written, null);
  assert.equal(dry.plan.rulings.curated.length, 1);
  assert.equal(dry.plan.rulings.docs.length, 1);
  assert.equal(dry.plan.rulings.docs[0].ruling, 'Holds: one String covers building text.');
  assert.equal(dry.plan.rulings.docs[0].via, 'review');
  assert.ok(dry.plan.rulings.docs[0].sources.includes('D-STRING-ONE1'));
  assert.ok(!existsSync(join(dir, why.RULINGS_FILE)) && !existsSync(join(dir, why.LINEAGE_FILE)));

  const first = backfill({ ...opts, write: true });
  assert.deepEqual(first.written.rulings.map(r => r.duplicate), [false, false]);
  assert.deepEqual(first.written.edges, ['D-STRING-ONE1 <- D-TEXT-FIXED1']);
  assert.equal(why.readRulings(dir).length, 2);
  assert.equal(why.showWhy(dir, 'D-TEXT-FIXED1').current.id, 'D-STRING-ONE1');
  const again = backfill({ ...opts, write: true });
  assert.deepEqual(again.written.rulings.map(r => r.duplicate), [true, true]);
  const before = readFileSync(join(dir, why.RULINGS_FILE), 'utf8');

  // A machine path in a curated ruling, or an edge to an unknown ballot, is refused before any write.
  writeFileSync(curatedFile, JSON.stringify({ rulings: [{ ...ruling, title: 'Another', why: 'See /home/alice/notes.' }] }));
  assert.throws(() => backfill({ ...opts, write: true }), /personal|machine/i);
  writeFileSync(curatedFile, JSON.stringify({ rulings: [{ ...ruling, title: 'Another' }], edges: [{ successor: 'D-STRING-ONE1', predecessor: 'D-NOPE9' }] }));
  assert.throws(() => backfill({ ...opts, write: true }), /D-NOPE9/);
  assert.equal(readFileSync(join(dir, why.RULINGS_FILE), 'utf8'), before);
});
