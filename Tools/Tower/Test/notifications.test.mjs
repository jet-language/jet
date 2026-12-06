import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { once } from 'node:events';
import { mkdtempSync, mkdirSync, writeFileSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import * as db from '../App/store.mjs';
import { DEFAULTS } from '../App/config.mjs';
import { serve } from '../App/server.mjs';
import { renderNotifications } from '../App/UI/now.js';
import { diffIndex, applyIndexDelta } from '../App/UI/live-delta.js';

const cliModule = new URL('../App/cli.mjs', import.meta.url).href;
const invalid = fn => assert.throws(fn, error => error.code === 'E_INVALID');

function board() {
  const s = db.empty('Notify');
  const card = db.addCard(s, { title: 'Notification target', by: 'Pip' }, DEFAULTS);
  s.decisions.push(
    { id: 'D-OPEN', cardId: card.id, title: 'Open ballot', status: 'open' },
    { id: 'D-DRAFT', cardId: card.id, title: 'Draft ballot', status: 'open', draft: true },
  );
  return { s: db.normalize(s), card };
}

test('notifications post, validate, resolve links, hide drafts, and clear one or all', () => {
  const { s, card } = board();
  const first = db.postNotification(s, {
    title: 'Ballots updated',
    body: 'All 32 ballots are ready.',
    kind: 'ready',
    by: 'Orchestrator',
    links: [{ card: '#1' }, { decision: 'D-OPEN' }, { decision: 'D-DRAFT' }],
  });
  const second = db.postNotification(s, {
    title: 'Build alert',
    kind: 'alert',
    by: 'CI',
  });
  assert.equal(first.links[0].card, card.id);
  assert.equal(first.links[1].cardId, card.id);
  assert.deepEqual(s.notifications.map(n => n.id), [second.id, first.id]);

  const projected = db.projectBoard(db.normalize(s));
  assert.equal(projected.counts.notifications, 2);
  assert.equal(projected.notifications.length, 2);
  assert.equal(projected.notifications[1].links.some(l => l.decision === 'D-DRAFT'), false, 'draft links are stripped from owner projection');

  // Clear one notification
  db.clearNotification(s, second.id, { by: 'owner' });
  assert.equal(db.projectBoard(s).notifications.length, 1);
  assert.equal(db.listNotifications(s).length, 1);
  assert.equal(db.listNotifications(s, { all: true }).length, 2);

  // Clear all remaining notifications
  const cleared = db.clearAllNotifications(s, { by: 'owner' });
  assert.deepEqual(cleared, { count: 1, ids: [first.id] });
  assert.equal(db.projectBoard(s).notifications.length, 0);
  assert.equal(db.projectBoard(s).counts.notifications, 0);

  // Older boards without notifications normalize cleanly
  const legacy = db.empty();
  delete legacy.notifications;
  assert.deepEqual(db.normalize(legacy).notifications, []);
});

test('invalid notifications fail cleanly without mutating state', () => {
  const s = db.empty();
  invalid(() => db.postNotification(s, { title: ' ', by: 'Pip' }));
  invalid(() => db.postNotification(s, { title: 'Hi', by: '' }));
  invalid(() => db.postNotification(s, { title: 'Hi', by: 'Pip', kind: 'urgent' }));
  invalid(() => db.postNotification(s, { title: 'Hi', by: 'Pip', links: [{ card: '#1', decision: 'D' }] }));
  assert.throws(() => db.clearNotification(s, 'notif-missing'), error => error.code === 'E_NOT_FOUND');
  assert.deepEqual(s.notifications, []);
});

test('renderNotifications escapes HTML, renders markdown, clear controls, and empty state', () => {
  const emptyHtml = renderNotifications([]);
  assert.match(emptyHtml, /data-report="notifications"/);
  assert.match(emptyHtml, /All caught up/);
  assert.doesNotMatch(emptyHtml, /data-notif-clear-all/);

  const html = renderNotifications([{
    id: 'notif-1',
    title: '<script>Ballots Ready</script>',
    body: '**32 ballots** updated.',
    kind: 'ready',
    by: 'Orchestrator',
    created: '2026-12-06T18:00:00Z',
    links: [{ decision: 'D-OPEN', label: 'Vote now' }],
  }]);
  assert.match(html, /1 unread/);
  assert.match(html, /&lt;script&gt;Ballots Ready/);
  assert.doesNotMatch(html, /<script>/);
  assert.match(html, /<strong>32 ballots<\/strong>/);
  assert.match(html, /data-notif-clear="notif-1"/);
  assert.match(html, /data-notif-clear-all/);
  assert.match(html, /data-report-decision="D-OPEN"/);
});

test('SSE live-delta syncs notification add and clear incrementally', () => {
  const s = db.empty('Delta');
  const before = db.projectBoard(s);
  const posted = db.postNotification(s, { title: 'Ready', body: 'Done', kind: 'ready', by: 'Pip' });
  const afterPost = db.projectBoard(s);
  const postPatch = diffIndex(before, afterPost);
  assert.ok(postPatch.lists?.notifications?.upsert?.length === 1);
  assert.deepEqual(applyIndexDelta(before, postPatch).notifications, afterPost.notifications);

  db.clearNotification(s, posted.id, { by: 'owner' });
  const afterClear = db.projectBoard(s);
  const clearPatch = diffIndex(afterPost, afterClear);
  assert.deepEqual(clearPatch.lists?.notifications?.remove, [posted.id]);
  assert.deepEqual(applyIndexDelta(afterPost, clearPatch).notifications, []);
});

test('CLI notify post/list/clear and HTTP API + SSE work end-to-end', { timeout: 15000 }, async t => {
  const scratch = process.env.JET_TEST_SCRATCH || join(tmpdir(), 'jet-tower-test');
  mkdirSync(scratch, { recursive: true });
  const cwd = mkdtempSync(join(scratch, 'tower-notif-'));
  t.after(() => rmSync(cwd, { recursive: true, force: true }));
  const cli = (args, ok = true) => {
    const r = spawnSync(process.execPath, ['--input-type=module', '--eval',
      `const { run } = await import(${JSON.stringify(cliModule)}); await run(process.argv.slice(1));`,
      '--', ...args], { cwd, encoding: 'utf8', env: { ...process.env, TOWER_DATA: '' } });
    assert.equal(r.status === 0, ok, `${args.join(' ')}: ${r.stderr}\n${r.stdout}`);
    return r.stdout;
  };
  cli(['init', '--name', 'Notify CLI']);
  cli(['help', '--check']);
  writeFileSync(join(cwd, 'note.md'), 'All ballots are ready to vote.');
  const first = JSON.parse(cli(['notify', 'post', '--title', 'Ballots ready', '--file', 'note.md', '--kind', 'ready', '--by', 'Orchestrator', '--json']));
  assert.equal(first.body, 'All ballots are ready to vote.');
  assert.equal(first.kind, 'ready');
  const second = JSON.parse(cli(['notify', 'post', '--title', 'Second ping', '--body', 'Check build', '--by', 'CI', '--json']));
  assert.equal(JSON.parse(cli(['notify', 'list', '--json'])).length, 2);

  const server = serve(db.openStore(join(cwd, '.tower')), 0, false);
  await once(server, 'listening');
  t.after(() => server.close());
  const url = `http://localhost:${server.address().port}`;
  const listed = await (await fetch(`${url}/api/notifications`)).json();
  assert.equal(listed.length, 2);

  // Clear one via HTTP API (CLI channel header)
  const clearRes = await fetch(`${url}/api/notification/clear`, {
    method: 'POST',
    headers: { 'content-type': 'application/json', 'x-tower-client': 'cli' },
    body: JSON.stringify({ id: first.id, by: 'owner' }),
  });
  assert.equal(clearRes.status, 200);
  const clearJson = await clearRes.json();
  assert.equal(clearJson.state.notifications.length, 1);
  assert.equal(clearJson.state.notifications[0].id, second.id);

  // Clear remaining via CLI --all
  const clearedAll = JSON.parse(cli(['notify', 'clear', '--all', '--by', 'owner', '--json']));
  assert.equal(clearedAll.count, 1);
  assert.equal(JSON.parse(cli(['notify', 'list', '--json'])).length, 0);
  assert.equal(JSON.parse(cli(['notify', 'list', '--all', '--json'])).length, 2);
});
