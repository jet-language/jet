import {
  boardEpochs, cardMatches, cardNumberQuery, sortCards, sortCriteria, parseSort, CARD_SORTS, CRITERIA_SORTS, ownerVerifyQueue, openAcceptanceBallot, ownerDecisions,
  evidenceMedia, acceptanceReadiness, cardDeletePlan, cardDeletePayload, epochLabel, proofCommand, epochChain, closestCards, refLinks,
} from './board-state.js';
import { renderMarkdown, splitBlocks } from './markdown.js';
import { buildDoneMessageQueue, renderDoneMessageQueue } from './done-messages.js';
import { applyIndexDelta } from './live-delta.js';
import { renderNotifications, renderNowReports, refreshRelativeTimes, briefingBody } from './now.js';
import { renderBallotIntro, lossText } from './ballot.js';

import { gauntletDetail, projectGauntletStandings, renderGauntletDetail, renderGauntletStandings } from './gauntlet.js';
// Tower client. Vanilla JS, no framework, no build.
// Two views: Now (everything blocked on the owner) and Board (epochs →
// milestones → cards). The beacon on the left edge carries one lit segment
// per owner-blocking item; clearing them darkens it.

let S = null;                 // projected state from /api/state
let VIEW = 'now';
let openCard = null;
let focusIds = null, focusIdx = 0, focusFacet = null, askOpen = false, focusCompare = false;
let detailShown = null;        // { id, json } of the card the modal currently shows
let detailRequest = 0;         // newest /api/card request; older answers are dropped
const pick = {};              // decisionId -> tentative option key

const $ = (s, r = document) => r.querySelector(s);
const el = (h) => { const t = document.createElement('template'); t.innerHTML = h.trim(); return t.content.firstElementChild; };
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const PHASE_LABELS = Object.freeze({
  deciding: 'Deciding', planning: 'Planning', ready: 'Ready', building: 'Building',
  verify: 'Review', done: 'Done', frozen: 'Frozen', triage: 'Planning',
});
const safePhase = (value) => Object.hasOwn(PHASE_LABELS, value) ? value : 'planning';
const phaseLabel = (value) => PHASE_LABELS[safePhase(value)];
const CRITERION_STATUSES = Object.freeze(new Set(['open', 'met', 'verified']));
const safeCriterionStatus = (value) => CRITERION_STATUSES.has(value) ? value : 'open';
// `#N`, `#N cM` and (with config commitUrl) commit SHAs as links; see refLinks.
const links = (html) => refLinks(html, { commitUrl: S?.config?.commitUrl || '' });
const md = (s) => links(esc(s).replace(/`([^`]+)`/g, '<code>$1</code>').replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>')
  .split(/\n{2,}/).map(p => `<p>${p.replace(/\n/g, '<br>')}</p>`).join(''));

// ---- tiny generic syntax highlighter (tokenize, then escape per token) ----
const HL_KW = new Set(('fn func function def let var const val mut return yield if elif else match switch case when default for while loop do in of as is import use mod module package from pub priv private public protected internal static struct enum trait impl interface type class extends implements where async await comptime defer go chan select new self this super sizeof typeof null nil none None true false True False and or not break continue throw try catch finally with lambda then begin end macro derive emit').split(' '));
function hl(src) {
  const re = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/|#\s[^\n]*)|([#@][A-Za-z_]\w*)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|`(?:\\.|[^`\\])*`)|(0[xX][0-9a-fA-F_]+|\d[\d_]*(?:\.\d[\d_]*)?(?:[eE][+-]?\d+)?)|([A-Za-z_$]\w*)|(\s+)|([\s\S])/g;
  let m, out = '';
  while ((m = re.exec(src))) {
    if (m[1]) out += `<span class="hl-c">${esc(m[1])}</span>`;
    else if (m[2]) out += `<span class="hl-t">${esc(m[2])}</span>`;
    else if (m[3]) out += `<span class="hl-s">${esc(m[3])}</span>`;
    else if (m[4]) out += `<span class="hl-n">${esc(m[4])}</span>`;
    else if (m[5]) {
      const w = m[5], next = src[re.lastIndex];
      if (HL_KW.has(w)) out += `<span class="hl-k">${esc(w)}</span>`;
      else if (next === '(') out += `<span class="hl-f">${esc(w)}</span>`;
      else if (/^[A-Z]/.test(w)) out += `<span class="hl-t">${esc(w)}</span>`;
      else out += esc(w);
    } else if (m[6]) out += m[6];
    else out += esc(m[7]);
  }
  return out;
}
const codeBlock = (s) => `<pre class="code">${hl(s || '')}</pre>`;

// ---- api ------------------------------------------------------------------
let toastTimer = null;
function toast(text, err = false) {
  const t = $('#toast');
  t.textContent = text; t.className = 'toast' + (err ? ' toast--err' : ''); t.hidden = false;
  clearTimeout(toastTimer); toastTimer = setTimeout(() => { t.hidden = true; }, err ? 5000 : 2200);
}
// Undoable actions surface a toast with an Undo button; expectRev pins the
// undo to the state the action produced, so it can never revert someone
// else's interleaved write.
const UNDOABLE = { 'card/delete': 'Card deleted', 'clearance': 'Decision recorded', 'clearance/batch': 'Decisions recorded', 'idea/delete': 'Idea dismissed', 'milestone/delete': 'Milestone deleted', 'notification/clear': 'Notification cleared', 'notification/clear-all': 'Notifications cleared' };

const api = async (route, payload, headers = {}) => {
  let r;
  try {
    r = await fetch('/api/' + route, { method: 'POST', headers: { 'content-type': 'application/json', ...headers }, body: JSON.stringify(payload || {}) });
  } catch {
    toast('server unreachable — action NOT saved', true);
    throw new Error('offline');
  }
  const j = await r.json().catch(() => ({}));
  if (!r.ok || j.ok === false) { toast(j.message || `request failed: ${route}`, true); throw new Error(j.message || route); }
  if (j.state) applyState(j.state, { own: true });
  if (UNDOABLE[route] && j.state) undoToast(UNDOABLE[route], j.state.meta.rev);
  return j.result;
};

// ---- live state: SSE deltas first, gentle polling as fallback ---------------
// Agents write the board many times an hour. Every change is merged into the
// page as it arrives — never a "refresh" prompt — without losing what the
// owner is doing: scroll position, filters, open sections, the open card and
// any text being typed stay put (see captureEditing/restoreEditing). Only a
// live text selection in the main view defers the main view's redraw until
// the selection is released.
let es = null;
let viewPending = false;
let reloadWanted = false;

// Typing anywhere, an open modal, focus mode, or an unsaved draft: a server
// upgrade reload waits for all of them.
function ownerBusy() {
  if (focusIds || openCard || guidanceDraft !== null || docsDirty) return true;
  const a = document.activeElement;
  if (a && (/INPUT|TEXTAREA|SELECT/.test(a.tagName) || a.isContentEditable)) return true;
  return [...document.querySelectorAll('[data-keep]')].some(isDirtyField);
}

function selectionHold() {
  const sel = window.getSelection?.();
  return !!sel && !sel.isCollapsed && $('#view').contains(sel.anchorNode);
}

function applyState(next, { own = false } = {}) {
  if (!next?.meta) return;
  // The server was upgraded/restarted: new UI code may be waiting. Keep the
  // data current now and reload once the owner is idle.
  if (S?.boot && next.boot && S.boot !== next.boot) {
    reloadWanted = true;
    setBoard({ ...next, boot: S.boot }, { own });
    return maybeReload();
  }
  if (S && next.meta.rev < S.meta.rev) return;                  // older than what we hold
  if (S && next.meta.rev === S.meta.rev && !own) return;         // nothing new
  setBoard(next, { own });
}

// An own write redraws now; agent writes arrive in bursts, so those redraw
// once per frame (and not at all while the tab is hidden).
let liveFrame = 0;
function setBoard(next, { own = false } = {}) {
  const first = !S;
  S = next;
  if (first) return render();
  if (own) {
    cancelAnimationFrame(liveFrame);
    liveFrame = 0;
    return liveRender({ own });
  }
  liveFrame ||= requestAnimationFrame(() => { liveFrame = 0; liveRender(); });
}

function maybeReload() {
  if (!reloadWanted || ownerBusy()) return;
  try { sessionStorage.setItem('tower.scroll', String(window.scrollY)); } catch { /* private mode */ }
  location.reload();
}

// Board-driven views redraw on every change; Docs, AGENTS.md, Gauntlet and
// Why / History hold their own drafts and data, so only the chrome updates under them.
const LIVE_VIEWS = new Set(['now', 'board']);
function liveRender({ own = false } = {}) {
  renderBeacon();
  renderChrome();
  if (LIVE_VIEWS.has(VIEW)) {
    if (!own && selectionHold()) viewPending = true;
    else { viewPending = false; renderPreservingScroll(); }
  }
  if (focusIds) refreshFocus();
  if (openCard) refreshDetail();
}

function flushPending() {
  if (viewPending && !selectionHold()) { viewPending = false; renderPreservingScroll(); }
  maybeReload();
}
document.addEventListener('focusout', () => setTimeout(flushPending, 80));
document.addEventListener('selectionchange', () => { const s = window.getSelection?.(); if (s?.isCollapsed) setTimeout(flushPending, 300); });

// ---- in-progress edits survive redraws -------------------------------------
// Any field carrying data-keep, an id, or a card-modal data-fld is matched
// across a redraw. A field the owner is typing in, or has changed without
// saving, is moved into the new DOM as the same node — value, caret, and undo
// history intact. data-base holds the stored value the field was rendered
// from; if a live update changed that value underneath an edit, the owner's
// text wins and a small note appears on that field only.
const keepKey = (node) => node.dataset.keep || node.id || (node.dataset.fld ? `fld:${node.dataset.fld}` : null);
const isTextField = (node) => node.isContentEditable
  || node.tagName === 'TEXTAREA'
  || (node.tagName === 'INPUT' && !['checkbox', 'radio', 'button', 'submit'].includes(node.type));
function isDirtyField(node) {
  if (!isTextField(node)) return false;
  if (node.isContentEditable) return node.dataset.dirty === '1';
  return node.value !== node.defaultValue;
}
document.addEventListener('input', (e) => {
  if (e.target?.isContentEditable) e.target.dataset.dirty = '1';
}, true);

const KEEP_FIELDS = 'input, textarea, select, [contenteditable]';
function captureEditing(root) {
  const fields = new Map();
  for (const node of root.querySelectorAll(KEEP_FIELDS)) {
    const key = keepKey(node);
    if (!key) continue;
    const focused = node === document.activeElement;
    // A select saves on change, so only an open (focused) one is carried.
    if (node.tagName === 'SELECT' ? !focused : (!isTextField(node) || (!focused && !isDirtyField(node)))) continue;
    const sel = window.getSelection?.();
    const range = focused && node.isContentEditable && sel?.rangeCount ? sel.getRangeAt(0) : null;
    fields.set(key, {
      node, focused,
      start: node.selectionStart ?? null, end: node.selectionEnd ?? null,
      range: range && node.contains(range.startContainer)
        ? [range.startContainer, range.startOffset, range.endContainer, range.endOffset] : null,
    });
  }
  const toggles = new Map();
  for (const node of root.querySelectorAll('[data-keep-toggle]')) {
    toggles.set(node.dataset.keepToggle, { open: node.open, hidden: node.hidden });
  }
  const scrolls = new Map();
  for (const node of root.querySelectorAll('[data-keep-scroll]')) scrolls.set(node.dataset.keepScroll, node.scrollTop);
  return { fields, toggles, scrolls };
}

function restoreEditing(root, kept) {
  for (const [key, state] of kept.toggles) {
    const node = root.querySelector(`[data-keep-toggle="${CSS.escape(key)}"]`);
    if (!node) continue;
    if ('open' in node && state.open !== undefined) node.open = state.open;
    node.hidden = state.hidden;
  }
  for (const [key, state] of kept.fields) {
    const fresh = [...root.querySelectorAll(KEEP_FIELDS)].find(n => keepKey(n) === key && n !== state.node);
    if (!fresh) continue;
    const old = state.node;
    const newBase = fresh.dataset.base;
    const dirty = isDirtyField(old);
    if (dirty && old.dataset.base !== undefined && newBase !== undefined && old.dataset.base !== newBase) {
      old.dataset.conflict = newBase;
    }
    if (newBase !== undefined) old.dataset.base = newBase;
    if (!dirty) {
      // Focused but untouched: carry the node (focus, caret) but show the
      // current stored value.
      if (old.tagName === 'SELECT') old.value = fresh.value;
      else if (!old.isContentEditable) { old.defaultValue = fresh.defaultValue; old.value = fresh.value; }
      else if (old.classList.contains('is-raw')) { if (old.textContent !== newBase) old.textContent = newBase ?? ''; }
      else if (old.innerHTML !== fresh.innerHTML) old.innerHTML = fresh.innerHTML;
    }
    fresh.replaceWith(old);
    if (old.dataset.conflict !== undefined && isDirtyField(old)) {
      old.insertAdjacentElement('afterend', el(`<div class="fld-note" role="status">An agent changed this to “${esc(String(old.dataset.conflict).slice(0, 140))}” while you were editing. Your text is kept and saves when you leave the field.</div>`));
    }
    if (!state.focused) continue;
    old.focus({ preventScroll: true });
    if (state.range) {
      try {
        const r = document.createRange();
        r.setStart(state.range[0], state.range[1]);
        r.setEnd(state.range[2], state.range[3]);
        const sel = window.getSelection();
        sel.removeAllRanges();
        sel.addRange(r);
      } catch { /* caret target vanished; focus is enough */ }
    } else if (state.start != null && old.setSelectionRange) {
      try { old.setSelectionRange(state.start, state.end); } catch { /* number inputs */ }
    }
  }
  for (const [key, top] of kept.scrolls) {
    const node = root.querySelector(`[data-keep-scroll="${CSS.escape(key)}"]`);
    if (node) node.scrollTop = top;
  }
}

// Redraw `root` with `draw()`, carrying in-progress edits across. Removing a
// focused field fires blur in some browsers; `transplanting` tells blur-save
// handlers that this is a redraw, not the owner leaving the field.
let transplanting = false;
function redrawKeeping(root, draw) {
  const kept = captureEditing(root);
  transplanting = true;
  try {
    draw();
    restoreEditing(root, kept);
  } finally {
    transplanting = false;
  }
}

function renderPreservingScroll() {
  const y = window.scrollY;
  redrawKeeping($('#view'), renderView);
  window.scrollTo(0, y);
}

function connectStream() {
  const qs = S ? `?rev=${encodeURIComponent(S.meta.rev)}&boot=${encodeURIComponent(S.boot || '')}` : '';
  try { es = new EventSource('/api/stream' + qs); } catch { return scheduleFallbackPoll(); }
  es.addEventListener('state', (e) => { try { applyState(JSON.parse(e.data)); } catch (err) { console.error(err); } });
  es.addEventListener('delta', (e) => { try { applyDelta(JSON.parse(e.data)); } catch (err) { console.error(err); refresh(); } });
  es.addEventListener('hello', (e) => {
    try { const h = JSON.parse(e.data); if (!S || h.boot !== S.boot || h.rev !== S.meta.rev) refresh(); } catch { refresh(); }
  });
  es.onerror = () => { es.close(); es = null; scheduleFallbackPoll(); checkVersion(); setTimeout(connectStream, 3000); };
}

function applyDelta(d) {
  if (!S || d.boot !== S.boot) return refresh();
  if (d.rev <= S.meta.rev) return;              // already have it (our own write)
  if (d.base !== S.meta.rev) return refresh();  // missed a step: resync
  setBoard(applyIndexDelta(S, d.patch));
}

let pollTimer = null;
function scheduleFallbackPoll() {
  clearInterval(pollTimer);
  pollTimer = setInterval(async () => {
    if (es || document.hidden) return;
    await refresh();
    checkVersion();
  }, 30_000);
}

// ---- stale-server banner (#522) --------------------------------------------
// Belt+braces to the self-restart watcher (App/restart.mjs): SRC_VERSION
// is stamped into index.html fresh on every request (server.mjs reads it off
// disk each time), so it always reflects the latest source on disk. /api/version
// reports what the running PROCESS actually loaded at boot (`start`). If those
// diverge, the watcher failed (or hasn't finished) and the process needs a
// restart — surface it instead of letting actions 404 silently.
const SRC_VERSION = document.querySelector('meta[name="tower-version"]')?.content || null;

let staleShown = false;
function setStaleBanner(stale) {
  if (stale === staleShown) return;
  staleShown = stale;
  const b = $('#stale-banner');
  if (!b) return;
  b.hidden = !stale;
  if (stale) b.textContent = 'Tower’s server process is running old code — restart `tower serve` to pick up the latest change.';
}
async function checkVersion() {
  if (!SRC_VERSION) return;
  try {
    const j = await (await fetch('/api/version')).json();
    setStaleBanner(j.start !== SRC_VERSION);
  } catch { /* offline; leave banner as it was */ }
}

async function refresh() {
  try {
    const r = await fetch('/api/state');
    const j = await r.json().catch(() => ({}));
    if (!r.ok || j.ok === false) {
      toast(j.message || 'request failed: /api/state', true);
      return;
    }
    applyState(j);
  } catch { /* offline */ }
}

// ---- derived --------------------------------------------------------------
const noticeCards = () => S?.notices?.cards || [];
function allCards() {
  const byId = new Map((S.cards || []).map(c => [c.id, c]));
  for (const c of noticeCards()) if (!byId.has(c.id)) byId.set(c.id, c);
  return [...byId.values()];
}
const questionsFor = (cardId) => (S.questions || []).filter(q => q.cardId === cardId);
const cardById = (id) => allCards().find(c => c.id === id);
const ticket = (c) => '#' + esc(c.num ?? '');
const CFG = () => S.config || {};
const TERM = (k, fb) => ((CFG().terms || {})[k] || fb);
const epochTag = (e) => epochLabel(e, { name: false });
const openDecisions = () => S.decisions.filter(d => d.status !== 'ratified' && !d.draft);
const openGenericDecisions = () => openDecisions().filter(d => d.group !== 'acceptance');
const ballotCount = () => openGenericDecisions().length + verifyQueue().length;

// waiting-time chip: shown once something has sat for 6+ hours
function ageChip(iso) {
  if (!iso) return '';
  const h = (Date.now() - new Date(iso).getTime()) / 3.6e6;
  if (h < 6) return '';
  const label = h < 48 ? Math.round(h) + 'h' : Math.round(h / 24) + 'd';
  return `<span class="agechip ${h > 72 ? 'agechip--hot' : ''}" title="waiting ${label}">${label}</span>`;
}
function dateDay(iso) {
  if (!iso) return '—';
  const raw = String(iso);
  const d = new Date(raw.length <= 10 ? `${raw}T00:00:00Z` : raw);
  if (Number.isNaN(d.getTime())) return raw.slice(0, 10) || '—';
  return d.toISOString().slice(0, 10);
}
const ageOf = (it) => ['done', 'message'].includes(it.type)
  ? it.at
  : it.type === 'decision'
    ? it.decision.created
    : it.ballot ? it.ballot.created : it.card.updated;

// Owner review queue: ONLY needsAcceptance cards (visual/UI/UX/DX taste).
// Bare phase=verify is a legacy agent state — never surfaces on Now/beacon.
const verifyQueue = () => ownerVerifyQueue(S.cards);
const queueNotices = () => {
  const { done, messages } = buildDoneMessageQueue({
    cursor: S.meta.completionCursor,
    cards: [...(S.cards || []), ...noticeCards()],
    questions: [...(S.questions || []), ...(S.notices?.messages || [])],
  });
  return [
    ...messages.map(message => ({ ...message, type: 'message' })),
    ...done.map(item => ({ ...item, type: 'done' })),
  ];
};

// Every owner-blocking item, in the order the beacon + Now view show them.
// Acceptance ballots are excluded from the plain 'decision' bucket — they
// get the richer dedicated verification treatment below instead of the
// generic ballot deck.
function duties() {
  const out = queueNotices();
  for (const v of verifyQueue()) out.push({ type: 'verify', id: v.card.id, card: v.card, ballot: v.ballot });
  for (const d of openGenericDecisions()) out.push({ type: 'decision', id: d.id, decision: d });
  return out;
}

// ---- beacon -----------------------------------------------------------------
function renderBeacon() {
  const b = $('#beacon');
  const items = duties();
  b.innerHTML = '';
  b.classList.toggle('beacon--clear', !items.length);
  for (const it of items.slice(0, 40)) {
    const h = (Date.now() - new Date(ageOf(it) || Date.now()).getTime()) / 3.6e6;
    const title = it.type === 'message'
      ? `message: ${it.ref} ${it.title}`
      : it.type === 'done'
        ? `done: ${it.text}`
        : it.type === 'decision' ? it.decision.title : 'review: ' + it.card.title;
    const tone = ['done', 'message', 'verify'].includes(it.type)
      ? ` beacon__seg--${it.type}` : '';
    const seg = el(`<button class="beacon__seg${tone}" style="opacity:${Math.min(1, .55 + h / 96).toFixed(2)}" title="${esc(title)}"></button>`);
    seg.addEventListener('click', () => jumpTo(it));
    b.appendChild(seg);
  }
}
function jumpTo(it) {
  if (it.type === 'decision') focusAll(it.decision.id);
  else go('now');
}

// ---- chrome ------------------------------------------------------------------
const VIEWS = [
  { id: 'now', name: 'Now', count: () => ballotCount(), alert: true },
  { id: 'board', name: 'Board', count: () => S.cards.filter(c => c.phase !== 'done' && c.phase !== 'frozen').length },
  { id: 'closest', name: 'Closest' },
  { id: 'docs', name: 'Docs', count: () => docsFileCount() },
  { id: 'guidance', name: 'AGENTS.md' },
  { id: 'gauntlet', name: 'Gauntlet' },
  { id: 'why', name: 'Why / History' },
];
function docsFileCount() {
  if (!docsCache) return 0;
  return (docsCache.sections || []).reduce((n, s) => n + (s.files?.length || 0), 0) + (docsCache.scratch ? 1 : 0);
}
function renderChrome() {
  document.title = `Tower · ${S.meta.project || 'project'}`;
  $('#project-name').textContent = S.meta.project || '';
  const tabs = $('#tabs');
  tabs.innerHTML = '';
  for (const v of VIEWS) {
    const n = v.count?.();
    const decisions = v.alert ? openGenericDecisions().length : 0;
    const checks = v.alert ? verifyQueue().length : 0;
    const notifs = v.alert ? (S.notifications || []).length : 0;
    const badge = v.alert && (n || notifs)
      ? [
        notifs ? `<span class="tab__n tab__n--notif" title="${notifs} unread notification${notifs === 1 ? '' : 's'}">${notifs}</span>` : '',
        decisions ? `<span class="tab__n alert" title="${decisions} decisions">${decisions}</span>` : '',
        checks ? `<span class="tab__n tab__n--verify" title="${checks} owner checks">${checks}</span>` : '',
      ].join('')
      : v.count ? `<span class="tab__n">${esc(n)}</span>` : '';
    const t = el(`<button class="tab" aria-current="${VIEW === v.id}">${v.name}${badge}</button>`);
    t.addEventListener('click', () => go(v.id));
    tabs.appendChild(t);
  }
  const day = S.counts.today;
  $('#feed').innerHTML = `<b>${day.openCards}</b> Open Cards${dayChange(day.openCardsDelta)} · <b>${day.openCriteria}</b> Open Criteria${dayChange(day.openCriteriaDelta)} · <b>${S.counts.agentReady}</b> Agent-Ready`;
  updatePill();
}
// Today's change in an open count, against the board at the first write of the day.
const dayChange = (d) => d ? ` <span class="top__delta top__delta--${d > 0 ? 'up' : 'down'}" title="Since the start of ${esc(S.counts.today.date)}">${d > 0 ? '+' : ''}${d}</span>` : '';
function updatePill() {
  const decisions = openGenericDecisions().length;
  const checks = verifyQueue().length;
  const pill = $('#pill');
  pill.className = 'top__pill' + (decisions && checks ? ' top__pill--mixed'
    : checks ? ' top__pill--verify' : decisions ? '' : ' clear');
  pill.innerHTML = [
    decisions ? `<span class="top__status"><span class="beat"></span>${decisions} Decision${decisions === 1 ? '' : 's'}</span>` : '',
    checks ? `<span class="top__status top__status--verify"><span class="beat"></span>${checks} Owner Check${checks === 1 ? '' : 's'}</span>` : '',
  ].filter(Boolean).join('') || '&#10003; Tower Clear';
  pill.onclick = () => go('now');
}
function undoToast(label, rev) {
  const t = $('#toast');
  t.className = 'toast'; t.hidden = false;
  t.innerHTML = `${esc(label)} <button class="btn btn--sm" style="margin-left:10px" id="undo-btn">Undo</button>`;
  $('#undo-btn', t).addEventListener('click', async () => {
    t.hidden = true;
    await api('undo', { expectRev: rev });
    toast('Undone');
  });
  clearTimeout(toastTimer); toastTimer = setTimeout(() => { t.hidden = true; }, 7000);
}

// Now report sections fold per browser; the choice lives in localStorage so
// live redraws and reloads keep it.
const REPORT_STORE = 'tower.now.reports';
function reportFolds() {
  try { return JSON.parse(localStorage.getItem(REPORT_STORE) || '{}') || {}; } catch { return {}; }
}
function reportIsOpen(key, fallback) {
  const saved = reportFolds()[key];
  return typeof saved === 'boolean' ? saved : fallback;
}
function saveReportFold(key, open) {
  const folds = reportFolds();
  if (folds[key] === open) return;
  folds[key] = open;
  try { localStorage.setItem(REPORT_STORE, JSON.stringify(folds)); } catch { /* storage full or disabled */ }
}

// Sort choices (board cards, Closest, a card's criteria) are per browser too.
const SORT_STORE = 'tower.sort';
function sortChoices() {
  try { return JSON.parse(localStorage.getItem(SORT_STORE) || '{}') || {}; } catch { return {}; }
}
const savedSort = (name, sorts, fallback) => parseSort(sortChoices()[name], sorts) || parseSort(fallback, sorts);
function saveSort(name, sort) {
  const choices = sortChoices();
  choices[name] = `${sort.col}:${sort.dir}`;
  try { localStorage.setItem(SORT_STORE, JSON.stringify(choices)); } catch { /* storage full or disabled */ }
}
// Clicking the sorted column flips it; another column starts in its own direction.
const nextSort = (sort, col, sorts) => sort.col === col
  ? { col, dir: sort.dir === 'asc' ? 'desc' : 'asc' }
  : parseSort(col, sorts);
const sortOptions = (sorts, sort) => sorts.map(s => `<option value="${s.key}" ${sort.col === s.key ? 'selected' : ''}>Sort: ${esc(s.label)}</option>`).join('');
const sortDirButton = (id, sort) => `<button class="btn btn--ghost" id="${id}" aria-label="Reverse Sort" title="Reverse Sort">${sort.dir === 'asc' ? '↑' : '↓'}</button>`;

// ---- NOW ----------------------------------------------------------------------
function viewNow() {
  const v = $('#view');
  const items = duties();
  const decisions = openGenericDecisions().length;
  const checks = verifyQueue().length;
  const waiting = [
    decisions ? `<b>${decisions}</b> Decision${decisions === 1 ? '' : 's'}` : '',
    checks ? `<span class="owner-check-count"><b>${checks}</b> Owner Check${checks === 1 ? '' : 's'}</span>` : '',
  ].filter(Boolean).join(' & ');
  v.innerHTML = `<div class="viewhead"><h1 class="h1">Now</h1>
    <span class="viewhead__sub">${waiting ? `${waiting} Waiting on You` : 'No Decisions or Checks Waiting'}</span>
    ${openGenericDecisions().length ? `<div class="viewhead__actions"><button class="btn btn--red" id="focus-all">Decide All →</button></div>` : ''}</div>`;
  $('#focus-all')?.addEventListener('click', () => focusAll(openGenericDecisions()[0].id));

  v.appendChild(nowNotificationsNode());
  v.appendChild(nowReportsNode());

  const queue = doneMessageBlock();
  if (queue) v.appendChild(queue);

  const rec = recentlyDecidedBlock();
  if (rec) v.appendChild(rec);

  if (!items.length) {
    v.appendChild(el(`<div class="nowclear">
      <div class="nowclear__mark">▲</div>
      <div class="nowclear__t">Tower Clear — Nothing Blocked on You</div>
      <div class="nowclear__sub">${S.counts.agentReady} Agent-Ready Cards · New Ballots Land Here</div>
    </div>`));
    return;
  }

  const section = (title) => v.appendChild(el(`<div class="nowsection"><span class="nowsection__t">${title}</span><span class="nowsection__rule"></span></div>`));

  // #515: top priority placement — cards done building and waiting on the
  // owner's eyes go first only for needsAcceptance (visual/UX) cards.
  const verifies = items.filter(i => i.type === 'verify');
  if (verifies.length) section('Needs your visual check');
  for (const it of verifies) v.appendChild(dutyVerify(it.card, it.ballot));

  const decs = items.filter(i => i.type === 'decision');
  if (decs.length) section('Decisions');
  for (const it of decs) v.appendChild(dutyDecision(it.decision));
  updateNowSel();
}

let nowNotifs = null; // { html, node }
function nowNotificationsNode() {
  const html = renderNotifications(S.notifications || [], { isOpen: reportIsOpen });
  if (nowNotifs?.html === html) return nowNotifs.node;
  const node = el(`<div class="now-reports now-notifications">${html}</div>`);
  node.addEventListener('click', (event) => {
    const clearOne = event.target.closest('[data-notif-clear]');
    if (clearOne) {
      event.preventDefault();
      api('notification/clear', { id: clearOne.dataset.notifClear, by: 'owner' }).catch(() => {});
      return;
    }
    const clearAll = event.target.closest('[data-notif-clear-all]');
    if (clearAll) {
      event.preventDefault();
      api('notification/clear-all', { by: 'owner' }).catch(() => {});
      return;
    }
    const summary = event.target.closest('summary');
    const fold = summary?.parentElement;
    if (fold?.matches('details[data-report]') && node.contains(fold)) {
      setTimeout(() => saveReportFold(fold.dataset.report, fold.open), 0);
      return;
    }
    const button = event.target.closest('[data-report-card], [data-report-decision]');
    if (!button) return;
    const decision = S.decisions.find(d => d.id === button.dataset.reportDecision);
    if (decision && decision.group !== 'acceptance') return focusAll(decision.id);
    const cardId = decision?.cardId || button.dataset.reportCard;
    if (cardId) showDetail(cardId);
  });
  nowNotifs = { html, node };
  return node;
}

// The reports block is the heaviest part of Now and rarely changes, while
// agent writes redraw Now many times a minute. Reuse the built node while its
// HTML is unchanged; events are delegated so a reused node needs no rebinding.
let nowReports = null; // { html, node }
function nowReportsNode() {
  const html = renderNowReports(S, { isOpen: reportIsOpen });
  if (nowReports?.html === html) return nowReports.node;
  const node = el(`<div class="now-reports">${html}</div>`);
  node.addEventListener('click', (event) => {
    const summary = event.target.closest('summary');
    const fold = summary?.parentElement;
    // Only real clicks change the saved choice; a redraw's initial open state
    // also fires `toggle`, and that must not overwrite anything.
    if (fold?.matches('details[data-report]') && node.contains(fold)) {
      setTimeout(() => saveReportFold(fold.dataset.report, fold.open), 0);
      return;
    }
    const button = event.target.closest('[data-report-card], [data-report-decision]');
    if (!button) return;
    const decision = S.decisions.find(d => d.id === button.dataset.reportDecision);
    if (decision && decision.group !== 'acceptance') return focusAll(decision.id);
    const cardId = decision?.cardId || button.dataset.reportCard;
    if (cardId) showDetail(cardId);
  });
  // Folded past briefings arrive without a body; fill one when it is shown.
  node.addEventListener('toggle', () => {
    for (const fold of node.querySelectorAll('.report__history[open] details.report__past[open]')) {
      if (fold.querySelector(':scope > .report__body')) continue;
      const record = (S.briefings || []).find(b => `briefing:${b.id}` === fold.dataset.report);
      if (record) fold.insertAdjacentHTML('beforeend', briefingBody(record));
    }
  }, true);
  nowReports = { html, node };
  return node;
}

// ---- completed cards and durable agent messages ----------------------------
let doneQueueInit = false;
function doneMessageBlock() {
  const cursor = S.meta.completionCursor;
  if (!cursor && !doneQueueInit) {
    doneQueueInit = true;
    api('done/clear', { by: 'owner' }).catch(() => {});
  }
  const { done, messages } = buildDoneMessageQueue({
    cursor,
    cards: [...(S.cards || []), ...noticeCards()],
    questions: [...(S.questions || []), ...(S.notices?.messages || [])],
  });
  if (!done.length && !messages.length) return null;
  const node = el(renderDoneMessageQueue({ done, messages, since: cursor }));
  $('[data-clear-done]', node)?.addEventListener('click', () =>
    api('done/clear', { by: 'owner' }));
  node.querySelectorAll('[data-message-done]').forEach(button => button.addEventListener('click', () =>
    api('message/done', { id: button.dataset.messageDone, by: 'owner' })));
  node.querySelectorAll('[data-card]').forEach(button => button.addEventListener('click', () =>
    showDetail(button.dataset.card)));
  return node;
}

// ---- #461 walk-back buffer: collapsed, quiet strip of ratified-but-still- --
// live decisions, so a fresh ratification is a one-tap Reopen away.
function recentlyDecidedBlock() {
  const items = S.recentlyDecided || [];
  if (!items.length) return null;
  const days = (S.config || {}).retireAfterDays ?? 3;
  return collapsible('now-recent', false,
    `<span class="epoch__tag" style="color:var(--frost)">Recently decided</span><span class="epoch__name">reversible for ${esc(days)} days</span><span class="epoch__count">${items.length}</span>`,
    'epoch--off', (body) => {
      for (const r of items) {
        const c = cardById(r.cardId);
        const row = el(`<div class="idea"><span class="idea__t">${esc(r.title)}
            <span class="idea__note">→ ${esc(r.outcome)}${c ? ' · ' + ticket(c) : ''}${r.comment ? ' — ' + esc(r.comment) : ''}</span></span>
            <button class="btn btn--ghost btn--sm" data-reopen>Reopen</button></div>`);
        $('[data-reopen]', row).addEventListener('click', () => api('clearance/reopen', { decisionId: r.id, by: 'owner' }));
        body.appendChild(row);
      }
    });
}

// ---- j/k keyboard selection on the Now queue --------------------------------
let nowSel = -1;
function updateNowSel() {
  const cards = [...document.querySelectorAll('#view .duty')];
  cards.forEach((n, i) => n.classList.toggle('duty--sel', i === nowSel));
  if (nowSel >= 0 && cards[nowSel]) cards[nowSel].scrollIntoView({ block: 'nearest' });
}
function nowMove(delta) {
  const n = document.querySelectorAll('#view .duty').length;
  if (!n) return;
  nowSel = Math.max(0, Math.min(n - 1, nowSel + delta));
  updateNowSel();
}
function nowActivate() {
  const cards = [...document.querySelectorAll('#view .duty')];
  const node = cards[nowSel];
  if (node?.__primary) node.__primary();
  else node?.click?.();
}

function dutyDecision(d) {
  const c = cardById(d.cardId);
  const st = qState(d);
  const node = el(`<button class="duty" style="display:block;width:100%;text-align:left">
      <div class="duty__top"><span class="duty__kind">Decide</span>
        <span class="num">${esc(d.id)}</span>
        <span class="duty__meta">card ${c ? ticket(c) : '—'} · ${(d.options || []).length} options${d.rec ? ` · rec ${esc(d.rec)}` : ''}</span>
        ${st ? `<span class="qchip qchip--${st}">${st === 'open' ? '✎ awaiting answer' : '✓ question answered'}</span>` : ''}${ageChip(d.created)}</div>
      <h2 class="duty__title">${esc(d.title)}</h2>
      ${d.gist ? `<p class="duty__gist">${esc(d.gist)}</p>` : ''}
      <div class="duty__actions"><span class="btn btn--red btn--sm">Decide →</span></div>
    </button>`);
  node.addEventListener('click', () => focusAll(d.id));
  node.__primary = () => focusAll(d.id);
  return node;
}

// ---- needs-your-verification queue -----------------------------------------
function acceptanceContent(card, ballot) {
  const ci = ballot?.checkInstructions;
  if (ci && (Array.isArray(ci.proof) || 'visualCheck' in ci))
    return { proof: ci.proof || [], visualCheck: ci.visualCheck || null };
  const items = (card?.criteria || []);
  if (items.length)
    return { proof: items.map(i => `${i.text} — ${i.evidence ? i.evidence : i.status}`), visualCheck: null };
  const raw = (ballot && (ballot.detail || ballot.gist)) || 'No proof recorded on this card.';
  return { proof: [raw], visualCheck: null };
}
const PROOF_INLINE_MAX = 2;
// Stored board identifier prefix (see store.mjs); `/media/` serves the file.
const VISUAL_MEDIA_ROOT = 'docs/proposals/visual-acceptance/media/';
const mediaUrl = path => `/media/${String(path).slice(VISUAL_MEDIA_ROOT.length).split('/').map(encodeURIComponent).join('/')}`;

// Captured evidence. Screenshots open a gallery scoped to this card or
// ballot's own captures; videos play inline with native controls.
const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
function capturedEvidence(media) {
  if (!media.length) return `<section class="captured captured--pending" aria-label="Captured evidence">
    <h3 class="captured__title">Captured evidence</h3>
    <p>Capture pending. This visual check is not ready.</p>
  </section>`;
  const shots = media.filter(item => item.kind === 'image').length;
  const count = [shots && plural(shots, 'screenshot'), media.length - shots && plural(media.length - shots, 'video')].filter(Boolean).join(' · ');
  let shot = 0;
  return `<section class="captured" aria-label="Captured evidence">
    <div class="captured__head"><h3 class="captured__title">Captured evidence</h3><span class="captured__count">${count}</span></div>
    <div class="captured__grid">${media.map(item => {
      const src = mediaUrl(item.path);
      const state = item.state ? `<span class="captured__state">${esc(item.state)}</span>` : '';
      const visual = item.kind === 'image'
        ? `<button class="captured__open" type="button" data-shot="${shot++}" aria-label="View screenshot ${shot} of ${shots}: ${esc(item.caption)}"><img src="${esc(src)}" alt="${esc(item.alt)}" loading="lazy"></button>`
        : `<video src="${esc(src)}" aria-label="${esc(item.alt)}" controls preload="metadata"${item.poster ? ` poster="${esc(mediaUrl(item.poster))}"` : ''}></video>`;
      return `<figure class="captured__item">${visual}<figcaption>${state}<span>${esc(item.caption)}</span></figcaption></figure>`;
    }).join('')}</div>
  </section>`;
}

// One shared <dialog>; each open loads the screenshots of a single card or
// ballot, so arrows never wander into another card's captures.
let gallery = null;
function galleryDialog() {
  if (gallery) return gallery;
  const g = gallery = el(`<dialog class="gallery" aria-label="Screenshots">
    <div class="gallery__bar">
      <span class="gallery__pos" aria-live="polite"></span>
      <span class="gallery__caption"></span>
      <button class="gallery__x" type="button" aria-label="Close screenshots">×</button>
    </div>
    <div class="gallery__stage" tabindex="-1">
      <button class="gallery__nav" type="button" data-step="-1" aria-label="Previous screenshot">‹</button>
      <img alt="">
      <button class="gallery__nav" type="button" data-step="1" aria-label="Next screenshot">›</button>
    </div>
    <div class="gallery__strip"></div>
  </dialog>`);
  g.shots = []; g.index = 0; g.opener = null;
  document.body.appendChild(g);
  $('.gallery__x', g).addEventListener('click', () => g.close());
  g.querySelectorAll('[data-step]').forEach(b => b.addEventListener('click', () => galleryGo(g.index + Number(b.dataset.step))));
  $('.gallery__strip', g).addEventListener('click', e => { const t = e.target.closest('[data-index]'); if (t) galleryGo(Number(t.dataset.index)); });
  g.addEventListener('click', e => { if (e.target === g) g.close(); });
  g.addEventListener('keydown', e => {
    e.stopPropagation();   // a modal owns its keys; the document handler would close the card on Escape
    if (e.key === 'ArrowLeft' || e.key === 'ArrowRight') { e.preventDefault(); galleryGo(g.index + (e.key === 'ArrowLeft' ? -1 : 1)); }
    else if (e.key === 'Home' || e.key === 'End') { e.preventDefault(); galleryGo(e.key === 'Home' ? 0 : g.shots.length - 1); }
  });
  g.addEventListener('close', () => { g.opener?.focus(); g.opener = null; });
  return g;
}
function galleryGo(index) {
  const g = gallery, n = g.shots.length;
  g.index = ((index % n) + n) % n;
  const shot = g.shots[g.index];
  const img = $('.gallery__stage img', g);
  img.src = shot.src; img.alt = shot.alt;
  $('.gallery__pos', g).textContent = `${g.index + 1} / ${n}`;
  $('.gallery__caption', g).innerHTML = `${shot.state ? `<span class="captured__state">${esc(shot.state)}</span>` : ''}<span>${esc(shot.caption)}</span>`;
  g.querySelectorAll('.gallery__strip [data-index]').forEach(t => t.toggleAttribute('aria-current', Number(t.dataset.index) === g.index));
  $('.gallery__strip [aria-current]', g)?.scrollIntoView({ block: 'nearest', inline: 'nearest' });
}
function openGallery(shots, index, opener) {
  const g = galleryDialog();
  g.shots = shots; g.opener = opener;
  g.classList.toggle('gallery--single', shots.length === 1);
  $('.gallery__strip', g).innerHTML = shots.map((s, i) =>
    `<button type="button" data-index="${i}" aria-label="Screenshot ${i + 1} of ${shots.length}: ${esc(s.caption)}"><img src="${esc(s.src)}" alt="" loading="lazy"></button>`).join('');
  galleryGo(index);
  g.showModal();
  $('.gallery__stage', g).focus();
}
function bindCapturedEvidence(root, media) {
  const shots = media.filter(item => item.kind === 'image')
    .map(item => ({ src: mediaUrl(item.path), alt: item.alt, caption: item.caption, state: item.state }));
  root.querySelectorAll('[data-shot]').forEach(button =>
    button.addEventListener('click', () => openGallery(shots, Number(button.dataset.shot), button)));
}

// Owner verification is deliberately transport-distinct from generic ballot
// clearance. Each click gets a short-lived challenge bound to this browser
// session, ballot, and outcome, then consumes it exactly once.
async function ownerAcceptance(decisionId, outcome, comment) {
  const headers = { 'x-tower-owner-action': 'verify' };
  const issued = await api('acceptance/challenge', { decisionId, outcome }, headers);
  return api('acceptance/resolve', { challenge: issued.challenge, decisionId, outcome, comment }, headers);
}

function dutyVerify(card, ballot) {
  const content = acceptanceContent(card, ballot);
  const media = evidenceMedia(card, ballot);
  const inline = content.proof.slice(0, PROOF_INLINE_MAX);
  const rest = content.proof.slice(PROOF_INLINE_MAX);
  // ownerVerifyQueue admits only ready cards: the D-ACCEPT ballot exists, agent
  // criteria are met, and the screen capture is attached.
  const yourCheck = content.visualCheck || 'Try the screen yourself. Check that it looks right and is easy to use. The agents have already checked that it works.';
  const node = el(`<div class="duty duty--verify">
      <div class="duty__top"><span class="duty__kind">Visual check</span>
        <span class="num">${ticket(card)}</span>
        <span class="duty__meta">${esc(ballot.id)}</span>${ageChip(ballot.created)}</div>
      <h2 class="duty__title">${esc(card.title)}</h2>
      <div class="verifyblock">
        <div class="verifyblock__h">What agents already proved</div>
        <ul class="verifyblock__list">${inline.map(t => `<li>${esc(t)}</li>`).join('') || '<li class="verifyblock__empty">(nothing recorded — open the card)</li>'}</ul>
        ${rest.length ? `<details class="verifyblock__more" data-keep-toggle="proof:${esc(card.id)}"><summary>+${rest.length} more</summary><ul class="verifyblock__list">${rest.map(t => `<li>${esc(t)}</li>`).join('')}</ul></details>` : ''}
        <div class="verifyblock__h">Your eyes only</div>
        <p class="verifyblock__visual">${esc(yourCheck)}</p>
      </div>
      ${capturedEvidence(media)}
      <div class="duty__actions">
        <button class="btn btn--amber btn--sm" data-accept>Accept — looks right</button>
        <button class="btn btn--ghost btn--sm" data-bounce>Bounce</button>
        <button class="btn btn--ghost btn--sm" data-open>Open card</button>
      </div>
      <div class="bouncebox" hidden data-keep-toggle="bounce:${esc(card.id)}">
        <textarea data-keep="bounce-text:${esc(card.id)}" placeholder="Why bounce this back? (recorded on the card)"></textarea>
        <button class="btn btn--amber btn--sm" data-bounce-send>Send bounce</button>
      </div>
    </div>`);
  const doAccept = () => ownerAcceptance(ballot.id, 'accept');
  $('[data-accept]', node).addEventListener('click', doAccept);
  node.__primary = doAccept;
  $('[data-open]', node).addEventListener('click', () => showDetail(card.id));
  const box = $('.bouncebox', node);
  $('[data-bounce]', node).addEventListener('click', () => { box.hidden = !box.hidden; if (!box.hidden) $('textarea', box).focus(); });
  $('[data-bounce-send]', node).addEventListener('click', () => {
    const comment = $('textarea', box).value.trim();
    ownerAcceptance(ballot.id, 'bounce', comment);
  });
  bindCapturedEvidence(node, media);
  return node;
}

// ---- BOARD ---------------------------------------------------------------------
const isOpen = (key, def) => { const t = (S.meta.ui.toggled || []).includes(key); return def ? !t : t; };

// Milestone titles carry their number as the first token ("UL4 · Runtime and
// production services"), which is the glanceable part. Strip the rest.
const milestoneOf = (c) => c.milestoneId ? (S.milestones || []).find(m => m.id === c.milestoneId) : null;
const milestoneTag = (m) => String(m.title || '').split('·')[0].trim() || m.id;

function cardTile(c) {
  const who = c.lane.who === 'owner' ? 'lane-owner' : c.lane.who === 'agent' ? 'lane-agent' : 'lane-none';
  const ms = milestoneOf(c);
  const phase = safePhase(c.phase);
  const node = el(`<button class="card ${c.lane.who === 'owner' ? 'needs-owner' : ''}" style="--stage:var(--s-${esc(phase)})">
      <div class="card__top">
        ${c.workOrder != null ? `<span class="order">${esc(c.workOrder)}</span>` : ''}
        <span class="num">${ticket(c)}</span>
        <span class="prio prio-${esc(c.priority)}">${esc(c.priority)}</span>
        ${ms ? `<span class="card__mile" title="${esc(ms.title)}">${esc(milestoneTag(ms))}</span>` : ''}
        <span class="card__kind">${esc(c.kind)}</span>
        ${phase === 'frozen' ? FROZEN_BADGE : ''}
        ${c.openQ ? `<span class="card__q">✎ ${esc(c.openQ)}</span>` : ''}
      </div>
      <h3 class="card__title">${esc(c.title)}</h3>
      <span class="card__dates">created ${esc(dateDay(c.created))} · edited ${esc(dateDay(c.updated))}</span>
      <span class="card__lane ${who}"><span class="pip"></span>${esc(c.lane.label)}</span>
    </button>`);
  node.addEventListener('click', () => {
    if (c.lane.lane === 'decide' && c.lane.decisions?.length) focusAll(c.lane.decisions[0]);
    else showDetail(c.id);
  });
  return node;
}
const grid = (cards) => { const g = el('<div class="grid"></div>'); cards.forEach(c => g.appendChild(cardTile(c))); return g; };
const FROZEN_BADGE = '<span class="frozen-badge" title="Frozen — owner-paused until you unfreeze it">❄ Frozen</span>';

function collapsible(key, def, headHTML, extraClass, buildBody) {
  const open = isOpen(key, def);
  const sec = el(`<section class="epoch ${extraClass} ${open ? 'is-open' : ''}">
      <button class="epoch__head"><span class="epoch__chev">▸</span>${headHTML}</button>
      <div class="epoch__body" ${open ? '' : 'hidden'}></div></section>`);
  $('.epoch__head', sec).addEventListener('click', () => toggleUi(key));
  if (open) buildBody($('.epoch__body', sec));
  return sec;
}

// Section open/closed state is stored on the board (shared across devices).
// Flip it locally first so the click answers instantly; the server write
// follows and its state replaces this local copy.
function toggleUi(key) {
  const toggled = new Set(S.meta.ui?.toggled || []);
  if (toggled.has(key)) toggled.delete(key); else toggled.add(key);
  S = { ...S, meta: { ...S.meta, ui: { ...(S.meta.ui || {}), toggled: [...toggled] } } };
  renderPreservingScroll();
  api('ui/toggle', { key }).catch(() => {});
}

// #461: archived count per epoch, fetched lazily (once an epoch section is
// opened) and cached in memory — cheap, no localStorage, refetches on reload.
const archivedCountCache = {};
async function archivedCountFor(epochId) {
  if (archivedCountCache[epochId] != null) return archivedCountCache[epochId];
  try {
    const j = await (await fetch(`/api/history?epoch=${encodeURIComponent(epochId)}&count=1`)).json();
    archivedCountCache[epochId] = j.count || 0;
  } catch { archivedCountCache[epochId] = 0; }
  return archivedCountCache[epochId];
}

// #464/#merge: Board = Radar's body (roadmap ledger × ops table: per-epoch
// burndown, milestone stalls, sortable/inline-editable/filterable card
// table) fused with the old Board tab's idea-capture + new-card UI. See
// README.md.
let radarFilterText = '';
let radarWorkflow = 'all';
let radarPriority = 'all';
let radarKind = 'all';       // card kind: task | feature | idea | bug
let radarMilestone = null;   // milestone id — drills the board down to one milestone
let radarRecent = false;     // flatten all cards, newest first
let radarSort = savedSort('cards', CARD_SORTS, 'workflow');
function setRadarSort(sort) { radarSort = sort; saveSort('cards', sort); }

const milestoneById = (id) => (S.milestones || []).find(m => m.id === id) || null;
// A milestone filter narrows to that milestone's unfinished cards; the filter
// bar still counts the done ones.
function radarMatches(c, needle) {
  return cardMatches(c, {
    text: needle,
    workflow: radarWorkflow,
    priority: radarPriority,
    kind: radarKind,
    milestone: radarMilestone,
  });
}

// ---- closest: the cards nearest to done --------------------------------------
// Fewest workable open criteria first; blocked criteria count separately, so a
// card whose last rows wait on other work does not pose as nearly done.
let closestEpoch = '';
let closestSort = savedSort('closest', CARD_SORTS, 'open');
function viewClosest() {
  const v = $('#view');
  const chain = epochChain(S.epochs, S.cards);
  const activeChain = chain.filter(e => e.role !== 'finished' && e.role !== 'frozen');
  const rows = closestCards(S.cards, S.epochs, { epoch: closestEpoch || null, sort: closestSort, priorities: CFG().priorities });
  const goalsTerm = TERM('epochs', 'Goals');
  const goalTerm = TERM('epoch', 'Goal');
  v.innerHTML = `<div class="viewhead"><h1 class="h1">Closest</h1>
      <span class="viewhead__sub">Cards Nearest to Done — Fewest Open Criteria First</span></div>
    <div class="chain">${activeChain.map(e => {
      return `<button type="button" class="chain__step chain__step--${e.role}${closestEpoch === e.id ? ' chain__step--selected' : ''}" data-chain-goal="${esc(e.id)}" title="${esc(e.name)} · ${e.openCards} Open Cards · ${e.openCriteria} Open Criteria">
        <b>${esc(e.label)}</b> <span class="chain__name">${esc(e.name)}</span>
        <span class="chain__meta">${e.openCards} Cards · ${e.openCriteria} Open${e.blockedCriteria ? ` · ${e.blockedCriteria} Blocked` : ''}</span>
      </button>`;
    }).join('<span class="chain__arrow">→</span>')}</div>
    <div class="radar-tools">
      <select id="closest-epoch" aria-label="Filter by ${esc(goalTerm)}">
        <option value="">All ${esc(goalsTerm)}</option>
        ${activeChain.map(e => `<option value="${esc(e.id)}" ${closestEpoch === e.id ? 'selected' : ''}>${esc(e.label)}${e.name ? ` ${esc(e.name)}` : ''}</option>`).join('')}
      </select>
      <select id="closest-sort" aria-label="Sort Cards">${sortOptions(CARD_SORTS, closestSort)}</select>
      ${sortDirButton('closest-direction', closestSort)}
      <span class="viewhead__sub">${rows.length} Card${rows.length === 1 ? '' : 's'}</span>
    </div>
    <div class="closest">${rows.map(({ card, crit }) => {
      const e = S.epochs.find(x => x.id === card.epoch);
      const ready = !crit.open && !crit.blocked;
      const ratio = crit.total ? `${crit.settled}/${crit.total}` : '—';
      return `<button type="button" class="closest__row${ready ? ' closest__row--ready' : ''}" data-card-id="${esc(card.id)}">
        <span class="closest__num">#${esc(card.num)}</span>
        <span class="closest__epoch">${esc(e ? epochTag(e) : card.epoch || '—')}</span>
        <span class="prio prio-${esc(card.priority || 'P2')}">${esc(card.priority || 'P2')}</span>
        <span class="closest__open">${ready ? 'Ready' : `${crit.open} Open`}</span>
        <span class="closest__ratio" title="${crit.settled} of ${crit.total} Criteria Settled">${ratio}</span>
        <span class="closest__blocked">${crit.blocked ? `${crit.blocked} Blocked` : ''}</span>
        <span class="closest__t">${esc(card.title)}</span>
      </button>`;
    }).join('') || '<div class="empty"><div class="empty__glyph">—</div><div>No Open Cards with Criteria</div></div>'}</div>`;
  const setClosestSort = (sort) => { closestSort = sort; saveSort('closest', sort); viewClosest(); };
  $('#closest-epoch').addEventListener('change', (ev) => { closestEpoch = ev.target.value; viewClosest(); });
  $('#closest-sort').addEventListener('change', (ev) => setClosestSort(parseSort(ev.target.value, CARD_SORTS)));
  $('#closest-direction').addEventListener('click', () => setClosestSort(nextSort(closestSort, closestSort.col, CARD_SORTS)));
  for (const btn of v.querySelectorAll('[data-chain-goal]')) {
    btn.addEventListener('click', () => { closestEpoch = closestEpoch === btn.dataset.chainGoal ? '' : btn.dataset.chainGoal; viewClosest(); });
  }
  for (const row of v.querySelectorAll('[data-card-id]')) row.addEventListener('click', () => showDetail(row.dataset.cardId));
}

function viewBoard() {
  const v = $('#view');
  const cardsMode = isOpen('radar-cards', false);
  const goalsTerm = TERM('epochs', 'Goals');
  v.innerHTML = `<div class="viewhead"><h1 class="h1">Board</h1>
      <span class="viewhead__sub">Goal Roadmap × Ops Table</span>
      <div class="viewhead__actions">
        <button class="btn btn--ghost" id="legend-btn" title="What the Colors Mean">Key</button>
        <button class="btn btn--ghost" id="radar-mode" title="Switch Between Table Rows and Card Tiles">${cardsMode ? '☰ Table View' : '⊞ Card View'}</button>
        <button class="btn btn--ghost" id="radar-recent" title="Show Every Card in One List, Newest First" aria-pressed="${radarRecent}">${radarRecent ? `☰ ${esc(goalsTerm)}` : 'Recent'}</button>
        <button class="btn btn--red" id="new-card">+ New Card</button>
      </div></div>
    <div class="capture"><input id="idea-input" placeholder="Capture an Idea — It Waits in Ideas Until You Make It a Card…">
      <button class="btn" id="idea-btn">Capture</button></div>
    <div class="radar-tools">
      <input id="radar-filter" aria-label="Filter Cards" placeholder="Search #12 #45 or a Title…" value="${esc(radarFilterText)}">
      <select id="radar-workflow" aria-label="Filter by Workflow">
        <option value="all">All Work</option>
        <option value="0" ${radarWorkflow === '0' ? 'selected' : ''}>In Progress</option>
        <option value="1" ${radarWorkflow === '1' ? 'selected' : ''}>Ready</option>
        <option value="2" ${radarWorkflow === '2' ? 'selected' : ''}>Plan</option>
        <option value="3" ${radarWorkflow === '3' ? 'selected' : ''}>Blocked</option>
        <option value="frozen" ${radarWorkflow === 'frozen' ? 'selected' : ''}>Frozen</option>
      </select>
      <select id="radar-priority" aria-label="Filter by Priority">
        <option value="all">All Priorities</option>
        ${(CFG().priorities || ['P0', 'P1', 'P2', 'P3']).map(p => `<option value="${esc(p)}" ${radarPriority === p ? 'selected' : ''}>${esc(p)}</option>`).join('')}
      </select>
      <select id="radar-kind" aria-label="Filter by Kind">
        <option value="all">All Kinds</option>
        ${(CFG().kinds || ['task', 'feature', 'idea', 'bug']).map(k => `<option value="${esc(k)}" ${radarKind === k ? 'selected' : ''}>${esc(k.charAt(0).toUpperCase() + k.slice(1))}</option>`).join('')}
      </select>
      <select id="radar-sort" aria-label="Sort Cards">${sortOptions(CARD_SORTS, radarSort)}</select>
      ${sortDirButton('radar-direction', radarSort)}
    </div>
    <div id="radar-body"></div>`;

  $('#new-card').addEventListener('click', async () => {
    const c = await api('card/add', { title: 'New Card', by: 'owner' });  // server defaults epoch to the active one
    if (c) showDetail(c.id);
  });
  $('#legend-btn').addEventListener('click', openLegend);
  const fire = async () => {
    const i = $('#idea-input'); const t = i.value.trim(); if (!t) return; i.value = '';
    await api('idea/add', { text: t, by: 'owner' }); toast('Captured');
  };
  $('#idea-btn').addEventListener('click', fire);
  $('#idea-input').addEventListener('keydown', e => { if (e.key === 'Enter') fire(); });
  $('#radar-mode').addEventListener('click', () => toggleUi('radar-cards'));
  $('#radar-recent').addEventListener('click', () => {
    radarRecent = !radarRecent;
    if (radarRecent && radarSort.col !== 'created' && radarSort.col !== 'updated') setRadarSort({ col: 'updated', dir: 'desc' });
    viewBoard();
  });
  $('#radar-filter').addEventListener('input', (e) => { radarFilterText = e.target.value; renderRadarBody(); });
  $('#radar-workflow').addEventListener('change', (e) => { radarWorkflow = e.target.value; renderRadarBody(); });
  $('#radar-priority').addEventListener('change', (e) => { radarPriority = e.target.value; renderRadarBody(); });
  $('#radar-kind').addEventListener('change', (e) => { radarKind = e.target.value; renderRadarBody(); });
  $('#radar-sort').addEventListener('change', (e) => { setRadarSort(parseSort(e.target.value, CARD_SORTS)); viewBoard(); });
  $('#radar-direction').addEventListener('click', () => { setRadarSort(nextSort(radarSort, radarSort.col, CARD_SORTS)); viewBoard(); });

  // Ideas bay — the triage half of idea-capture, kept from Board so a
  // captured idea has somewhere to be promoted or dismissed.
  const ideas = S.ideas.filter(b => b.status !== 'tagged');
  if (ideas.length) {
    const ideasSec = collapsible('board-ideas', true,
      `<span class="epoch__tag" style="color:var(--amber)">Ideas</span><span class="epoch__name">To Triage</span><span class="epoch__count">${ideas.length}</span>`,
      'epoch--off', (body) => {
        const wrap = el('<div class="ideas"></div>');
        for (const b of ideas) {
          const row = el(`<div class="idea"><span class="idea__t">${esc(b.text)}${b.note ? ` <span class="idea__note">— ${esc(b.note)}</span>` : ''}</span>
              <button class="btn btn--red btn--sm">Make Card</button><button class="btn btn--ghost btn--sm">Dismiss</button></div>`);
          const [mk, dl] = row.querySelectorAll('button');
          mk.addEventListener('click', async () => { const c = await api('idea/promote', { id: b.id, by: 'owner' }); if (c) showDetail(c.id); });
          dl.addEventListener('click', () => api('idea/delete', { id: b.id, by: 'owner' }));
          wrap.appendChild(row);
        }
        body.appendChild(wrap);
      });
    v.insertBefore(ideasSec, $('#radar-body', v));
  }

  renderRadarBody();
}

// One body per section, honoring the card/table mode toggle.
const radarList = (cards, cardsMode) => cardsMode ? grid(sortCards(cards, radarSort, CFG().priorities)) : opsTable(cards);

// Compute live progress percentage for a goal: milestones when present,
// otherwise settled criteria across active+done cards, otherwise done/total cards.
function goalProgress(r, cards) {
  const frozen = cards.filter(c => c.phase === 'frozen').length;
  const activeCards = cards.filter(c => c.phase !== 'frozen' && c.phase !== 'done');
  const allFrozen = activeCards.length === 0 && frozen > 0;
  if (r.milestoneTotal > 0) {
    return { pct: r.pct, allFrozen, frozen, label: `${r.milestonesMet}/${r.milestoneTotal} Milestones · ${r.pct}%` };
  }
  const doneCards = (S.cards || []).filter(c => c.epoch === r.id && c.phase === 'done' && c.track !== 'sidequest');
  let settled = 0, total = 0;
  for (const c of [...activeCards, ...doneCards]) {
    const crit = c.crit || { open: 0, blocked: 0, settled: 0, total: 0 };
    settled += crit.settled || 0;
    total += crit.total || 0;
  }
  const pct = total > 0 ? Math.round((settled / total) * 100) : (doneCards.length + activeCards.length > 0 ? Math.round((doneCards.length / (doneCards.length + activeCards.length)) * 100) : 0);
  const label = allFrozen ? `${frozen} Frozen` : total > 0 ? `${settled}/${total} Criteria Settled (${pct}%)` : `${r.done}/${r.active + r.done} Cards Done`;
  return { pct, allFrozen, frozen, settled, total, label };
}

// Compact scannable KPI strip at the top of the Board showing every goal's
// live progress bar and counts; clicking a tile scrolls to that goal.
function renderGoalStrip(radar, byEpoch) {
  if (!radar.length) return null;
  const strip = el('<div class="goal-strip" aria-label="Goal Overview"></div>');
  for (const r of radar) {
    const e = S.epochs.find(x => x.id === r.id);
    const cards = byEpoch.get(r.id) || [];
    const prog = goalProgress(r, cards);
    const cls = prog.allFrozen ? 'goal-tile--frozen' : r.role === 'active' ? 'goal-tile--active' : r.role === 'next' ? 'goal-tile--next' : '';
    const stat = prog.allFrozen
      ? `<span class="goal-tile__frost">❄ ${prog.frozen} Frozen</span>`
      : `<span><b>${r.active}</b> Open</span><span><b>${r.openCriteria}</b> Criteria</span>${prog.frozen ? `<span class="goal-tile__frost">❄ ${prog.frozen}</span>` : ''}`;
    const tile = el(`<button type="button" class="goal-tile ${cls}" data-jump-goal="${esc(r.id)}" title="${esc(prog.label)}">
      <div class="goal-tile__top">
        <span class="goal-tile__tag">${esc(e ? epochTag(e) : r.id)}</span>
        <span class="goal-tile__pct">${prog.allFrozen ? 'Frozen' : `${prog.pct}%`}</span>
      </div>
      <div class="goal-tile__name">${esc(r.name)}</div>
      <div class="goal-tile__bar"><i style="width:${prog.allFrozen ? 100 : prog.pct}%"></i></div>
      <div class="goal-tile__meta">${stat}</div>
    </button>`);
    tile.addEventListener('click', () => {
      const sec = document.querySelector(`[data-goal-section="${CSS.escape(r.id)}"]`);
      if (!sec) return;
      if (!sec.classList.contains('is-open')) sec.querySelector('.epoch__head')?.click();
      sec.scrollIntoView({ behavior: 'smooth', block: 'start' });
    });
    strip.appendChild(tile);
  }
  return strip;
}

function renderRadarBody() {
  const body = $('#radar-body');
  if (!body) return;
  const focused = document.activeElement === $('#radar-filter');
  body.innerHTML = '';
  const needle = radarFilterText.trim();
  const cardsMode = isOpen('radar-cards', false);
  const cards = S.cards || [];
  const radar = boardEpochs(S.radar || [], S.epochs, cards, S.milestones || []);

  // Milestone drill-down: a milestone belongs to exactly one goal, so matching
  // on milestoneId already pins the goal. Render one flat list, no sections —
  // the bar carries the context and the way back out.
  const drill = radarMilestone ? milestoneById(radarMilestone) : null;
  if (radarMilestone && !drill) radarMilestone = null;
  if (drill) {
    body.appendChild(milestoneFilterBar(drill));
    const hits = cards.filter(c => radarMatches(c, needle));
    body.appendChild(hits.length ? radarList(hits, cardsMode) : el(`<p class="epoch__goal">No Match</p>`));
    if (focused) $('#radar-filter')?.focus();
    return;
  }

  const hits = cards.filter(c => radarMatches(c, needle));
  if (needle) {
    body.appendChild(searchFilterBar(needle, hits.length));
    body.appendChild(hits.length ? radarList(hits, cardsMode) : el(`<p class="epoch__goal">No Match</p>`));
    if (focused) $('#radar-filter')?.focus();
    return;
  }
  if (radarRecent) {
    body.appendChild(recentFilterBar(hits.length));
    body.appendChild(hits.length ? radarList(hits, cardsMode) : el(`<p class="epoch__goal">No Cards</p>`));
    if (focused) $('#radar-filter')?.focus();
    return;
  }

  // Sidequests: their own section — off-plan work, not part of any goal.
  const sq = [];
  const byEpoch = new Map();
  for (const c of cards) {
    if (c.phase === 'done') continue;
    if (c.track === 'sidequest') sq.push(c);
    else if (c.epoch) byEpoch.set(c.epoch, [...(byEpoch.get(c.epoch) || []), c]);
  }

  const strip = renderGoalStrip(radar, byEpoch);
  if (strip) body.appendChild(strip);

  if (sq.length) body.appendChild(radarListSection('radar-sq', TERM('sidequest', 'Sidequests'), 'Off-Plan Work', sq.filter(c => radarMatches(c, needle)), sq.length, cardsMode, true));

  if (!radar.length && !sq.length) {
    body.appendChild(el(`<div class="empty"><div class="empty__glyph">—</div><div>No Active ${esc(TERM('epochs', 'Goals'))}</div></div>`));
    return;
  }
  for (const r of radar) body.appendChild(radarEpochSection(r, byEpoch.get(r.id) || [], needle, cardsMode));

  if (focused) $('#radar-filter')?.focus();
}

function setMilestoneFilter(id) {
  radarMilestone = radarMilestone === id ? null : id;
  renderRadarBody();
}

function milestoneFilterBar(m) {
  const done = m.progress?.done ?? 0;
  const total = m.progress?.total ?? 0;
  const count = m.progress?.met === true ? 'Milestone Met' : m.progress?.reviewReady === true ? 'Ready for Review' : `${done}/${total} Cards Done`;
  const bar = el(`<div class="milefilter">
      <span class="milefilter__tag">${esc(milestoneTag(m))}</span>
      <span class="milefilter__t">${esc(m.title)}</span>
      <span class="milefilter__n">${count}</span>
      <button class="btn btn--sm" data-clear>Clear Filter ✕</button>
    </div>`);
  $('[data-clear]', bar).addEventListener('click', () => setMilestoneFilter(null));
  return bar;
}

function searchFilterBar(text, count) {
  const nums = cardNumberQuery(text);
  const label = nums ? nums.map(n => `#${n}`).join(' ') : text;
  const bar = el(`<div class="milefilter">
      <span class="milefilter__tag">Search</span>
      <span class="milefilter__t">${esc(label)}</span>
      <span class="milefilter__n">${count} Card${count === 1 ? '' : 's'}</span>
      <button class="btn btn--sm" data-clear>Clear Filter ✕</button>
    </div>`);
  $('[data-clear]', bar).addEventListener('click', () => {
    radarFilterText = '';
    const input = $('#radar-filter');
    if (input) input.value = '';
    renderRadarBody();
  });
  return bar;
}

function recentFilterBar(count) {
  const by = radarSort.col === 'created' ? 'Created' : 'Modified';
  const bar = el(`<div class="milefilter">
      <span class="milefilter__tag">Recent</span>
      <span class="milefilter__t">Sorted by ${by}</span>
      <span class="milefilter__n">${count} Card${count === 1 ? '' : 's'}</span>
      <button class="btn btn--sm" data-clear>${esc(TERM('epochs', 'Goals'))} ✕</button>
    </div>`);
  $('[data-clear]', bar).addEventListener('click', () => { radarRecent = false; viewBoard(); });
  return bar;
}

// ---- legend / key ----------------------------------------------------------
const STAGE_HELP = [
  ['deciding', 'Deciding', 'Blocked on a Decision (Owner)'],
  ['planning', 'Planning', 'Agent Builds a Plan & Raises Decisions'],
  ['ready', 'Ready', 'Plan Vetted, Decisions Cleared — Ready to Implement'],
  ['building', 'Building', 'Implementation in Progress'],
  ['verify', 'Review', 'Owner Visual Review for Flagged Cards'],
  ['done', 'Done', 'Closed When Exit Criteria Are Met'],
  ['frozen', 'Frozen', 'Owner-Paused — Stays in Its Goal Section with a ❄ Badge'],
];

function openLegend() {
  const m = $('#detail');
  openCard = null;
  m.innerHTML = `<div class="modal__panel"><div class="modal__bar"><span class="num">Key</span>
      <span class="card__kind">What the Colors Mean</span>
      <button class="modal__x" title="Close (Esc)">×</button></div>
    <div class="modal__body">
      <div class="modal__h">Left Bar on a Card = Stage</div>
      <div class="legend">${STAGE_HELP.map(([id, name, desc]) => `<div class="legend__row"><span class="legend__bar" style="background:var(--s-${id})"></span><span class="legend__name">${name}</span><span class="legend__desc">${esc(desc)}</span></div>`).join('')}</div>
      <div class="modal__h">Work Order Badge</div>
      <p class="prose">The small number at the top-left of a card is its <b>Work Order</b> within its ${esc(TERM('epoch', 'Goal'))} — lower numbers come first. Cards without a number are unscheduled and sort last.</p>
      <div class="modal__h">Glowing Red = Needs You</div>
      <p class="prose">A card <b style="color:var(--red)">glows red</b> when the next move is yours — a decision to record, or a visual/UX acceptance check. The same red drives the beacon, the “Blocked on You” pill, and focus-mode dots.</p>
      <div class="modal__h">Blue = Finished</div>
      <p class="prose">A completed card reads <b style="color:var(--blue)">blue</b> on the beacon and in the Now queue. Blue is news, not a duty — nothing blue is waiting on you.</p>
      <div class="modal__h">Milestone Tag</div>
      <p class="prose">The <span class="card__mile">UL4</span>-style chip on a card is its milestone. Click a milestone row — or that chip in the table — to show only its cards. Typing a card number in Search does the same: matching cards come up in one list.</p>
      <div class="modal__h">Priority Chips</div>
      <div class="legend">
        <div class="legend__row"><span class="prio prio-P0">P0</span><span class="legend__desc">Urgent — Red (Glows)</span></div>
        <div class="legend__row"><span class="prio prio-P1">P1</span><span class="legend__desc">High — Amber</span></div>
        <div class="legend__row"><span class="prio prio-P2">P2</span><span class="legend__desc">Normal — Muted</span></div>
        <div class="legend__row"><span class="prio prio-P3">P3</span><span class="legend__desc">Low — Faint</span></div>
      </div>
      <p class="prose" style="margin-top:8px">Only P0/P1 carry color so the urgent ones pop; P2/P3 stay quiet on purpose.</p>
      <div class="modal__h">Action Tag (Bottom of Card)</div>
      <p class="prose"><span class="card__lane lane-owner"><span class="pip"></span>Needs You</span> · <span class="card__lane lane-agent"><span class="pip"></span>Agent Work</span> · <span class="card__lane lane-none"><span class="pip"></span>Waiting / Blocked</span>. It names the exact next move (e.g. “Decide”, “Ready to Implement”, “Review”).</p>
    </div></div>`;
  $('.modal__x', m).addEventListener('click', closeDetail);
  m.onclick = (e) => { if (e.target === m) closeDetail(); };
  m.hidden = false; $('#scrim').hidden = false;
}

function radarListSection(key, name, sub, shown, total, cardsMode, defOpen) {
  return collapsible(key, defOpen,
    `<span class="epoch__tag" style="color:var(--frost)">${esc(name)}</span><span class="epoch__name">${esc(sub)}</span><span class="epoch__count">${total}</span>`,
    'epoch--off', (body) => {
      body.appendChild(shown.length ? radarList(shown, cardsMode) : el(`<p class="epoch__goal">No Match</p>`));
    });
}

// One header per goal: its G label and name, its place in the chain, the
// criteria-backed progress bar, structured stat pills and today's delta.
function radarEpochSection(r, cards, needle, cardsMode) {
  const e = S.epochs.find(x => x.id === r.id);
  const prog = goalProgress(r, cards);
  const pills = [];
  if (r.milestoneTotal > 0) pills.push(`<span class="epoch__pill">${r.milestonesMet}/${r.milestoneTotal} Milestones</span>`);
  if (!prog.allFrozen) {
    pills.push(`<span class="epoch__pill epoch__pill--open"><b>${r.active}</b> Open</span>`);
    if (r.openCriteria) pills.push(`<span class="epoch__pill"><b>${r.openCriteria}</b> Criteria</span>`);
    if (r.blockedCriteria) pills.push(`<span class="epoch__pill epoch__pill--warn">${r.blockedCriteria} Blocked</span>`);
    if (r.done > 0) pills.push(`<span class="epoch__pill epoch__pill--done">${r.done} Done</span>`);
  }
  if (prog.frozen > 0) pills.push(`<span class="epoch__pill epoch__pill--frost">❄ ${prog.frozen} Frozen</span>`);
  const today = epochToday(r);
  if (today) pills.push(`<span class="epoch__pill epoch__pill--delta">${today}</span>`);
  const sec = collapsible('radar:' + r.id, !prog.allFrozen,
    `<span class="epoch__tag">${esc(e ? epochTag(e) : r.id)}</span><span class="epoch__name">${esc(r.name)}</span>${prog.allFrozen ? '<span class="epoch__role epoch__role--frozen">Frozen</span>' : chainBadge(r)}
     <span class="epoch__bar${prog.allFrozen ? ' epoch__bar--frozen' : ''}" title="${esc(prog.label)}"><i style="width:${prog.allFrozen ? 100 : prog.pct}%"></i></span>
     <span class="epoch__pct">${prog.allFrozen ? '—' : `${prog.pct}%`}</span>
     <span class="epoch__pills">${pills.join('')}</span>`,
    prog.allFrozen ? 'epoch--frozen' : '', (body) => {
      if (r.goal) body.appendChild(el(`<p class="epoch__goal">${esc(r.goal)}</p>`));
      body.appendChild(radarSparkline(r.burndown));
      if (r.milestones.length) body.appendChild(radarMilestones(r.milestones));
      const retired = retiredMilestones(r.id);
      if (retired) body.appendChild(retired);

      const ledgerLine = el(`<p class="epoch__goal" style="opacity:.6">Ledger: ${r.done} Done Live</p>`);
      body.appendChild(ledgerLine);
      archivedCountFor(r.id).then(n => { if (n) ledgerLine.textContent = `Ledger: ${r.done} Done Live · ${n} Archived`; });

      const shown = cards.filter(c => radarMatches(c, needle));
      body.appendChild(el(`<div class="radar__subhead">Cards</div>`));
      body.appendChild(shown.length ? radarList(shown, cardsMode) : el(`<p class="epoch__goal">${cards.length ? 'No Match' : 'No Cards'}</p>`));
    });
  sec.dataset.goalSection = r.id;
  return sec;
}

// The goal's place in the chain: the active goal and the next one carry
// their staffing (agents to put on them).
function chainBadge(r) {
  if (r.role !== 'active' && r.role !== 'next') return '';
  const term = TERM('epoch', 'Goal');
  const roleTitle = r.role === 'active' ? 'Active' : 'Next';
  return `<span class="epoch__role epoch__role--${r.role}" title="${r.role === 'active' ? `First Unfinished ${term} in Order` : `Next ${term} After Active`}">${roleTitle} · ${r.staff} Agent${r.staff === 1 ? '' : 's'}</span>`;
}
const criteriaLeftLabel = (r) => r.openCriteria || r.blockedCriteria
  ? ` · ${r.openCriteria} Open Criteria${r.blockedCriteria ? `, ${r.blockedCriteria} Blocked` : ''}` : '';
function epochToday(r) {
  const day = S.counts.today?.epochs?.[r.id];
  if (!day || (!day.openCardsDelta && !day.openCriteriaDelta)) return '';
  return `Today${day.openCardsDelta ? ` ${dayChange(day.openCardsDelta)} Cards` : ''}${day.openCriteriaDelta ? ` ${dayChange(day.openCriteriaDelta)} Criteria` : ''}`;
}

function radarSparkline(days) {
  const max = Math.max(1, ...days.map(d => d.n));
  const todayKey = new Date().toISOString().slice(0, 10);
  const bars = days.map(d => {
    const h = d.n ? Math.max(3, Math.round((d.n / max) * 22)) : 2;
    const cls = 'spark__bar' + (d.day === todayKey ? ' spark__bar--today' : '');
    return `<i class="${cls}" style="height:${h}px" title="${esc(d.day)}: ${esc(d.n)} done"></i>`;
  }).join('');
  return el(`<div class="spark" aria-label="30-day burndown">${bars}</div>`);
}

function radarMilestones(ms) {
  const wrap = el(`<div class="miles"><div class="miles__h">${esc(TERM('milestones', 'Milestones'))}</div></div>`);
  for (const m of ms) {
    const pct = m.total ? Math.round(m.done / m.total * 100) : 0;
    const stalled = m.stalledDays != null && m.stalledDays > 5;
    const count = m.met ? 'met' : m.reviewReady ? 'ready for review' : `${m.done}/${m.total}`;
    const row = el(`<button class="mile ${m.met ? 'mile--met' : m.reviewReady ? 'mile--review' : ''}" type="button" title="${esc(m.goal || 'Show only this milestone')}">
        <span class="mile__dot">${m.met ? '✓' : m.reviewReady ? '!' : '◇'}</span>
        <span class="mile__t">${esc(m.title)}</span>
        <span class="mile__bar"><i style="width:${m.met ? 100 : pct}%"></i></span>
        <span class="mile__n">${count}</span>
        ${stalled ? `<span class="agechip agechip--hot" title="no activity in ${m.stalledDays}d">⚠ stalled ${m.stalledDays}d</span>` : ''}
      </button>`);
    row.addEventListener('click', () => setMilestoneFilter(m.id));
    wrap.appendChild(row);
  }
  return wrap;
}

// Retired milestones stay on record, folded under their epoch.
function retiredMilestones(epochId) {
  const ms = (S.milestones || []).filter(m => m.epochId === epochId && m.status === 'retired');
  if (!ms.length) return null;
  const wrap = el(`<details class="miles miles--retired"><summary class="miles__h">Retired (${ms.length})</summary></details>`);
  for (const m of ms) {
    wrap.appendChild(el(`<div class="mile mile--retired" title="${esc(m.goal || m.title)}">
        <span class="mile__dot">×</span>
        <span class="mile__t">${esc(m.title)}</span>
        <span class="mile__n">${esc(m.retired?.reason || 'retired')}</span>
      </div>`));
  }
  return wrap;
}

const OPS_COLS = [
  { k: 'num', label: '#' },
  { k: 'title', label: 'Title' },
  { k: 'milestone', label: 'Milestone' },
  { k: 'lane', label: 'Lane' },
  { k: 'priority', label: 'Priority' },
  { k: 'workOrder', label: 'Order' },
  { k: 'created', label: 'Created' },
  { k: 'updated', label: 'Modified' },
];
function opsTable(cards) {
  const sorted = sortCards(cards, radarSort, CFG().priorities);
  const milestones = new Map((S.milestones || []).map(m => [m.id, m]));
  const priorities = CFG().priorities || ['P0', 'P1', 'P2', 'P3'];
  const wrap = el(`<div class="opswrap"><table class="ops"><thead><tr>
      ${OPS_COLS.map(c => `<th data-col="${c.k}">${esc(c.label)}${radarSort.col === c.k ? (radarSort.dir === 'asc' ? ' ▲' : ' ▼') : ''}</th>`).join('')}
    </tr></thead><tbody>${sorted.map(c => opsRowHTML(c, milestones, priorities)).join('')}</tbody></table></div>`);
  wrap.querySelectorAll('th').forEach(th => th.addEventListener('click', () => {
    setRadarSort(nextSort(radarSort, th.dataset.col, CARD_SORTS));
    viewBoard();
  }));
  // One listener per table, not per row: the board stays quick with hundreds of cards.
  const tbody = $('tbody', wrap);
  tbody.addEventListener('click', (ev) => {
    const mile = ev.target.closest('[data-mile]');
    if (mile) return setMilestoneFilter(mile.dataset.mile);
    if (/INPUT|SELECT|OPTION/.test(ev.target.tagName)) return;
    const row = ev.target.closest('tr[data-card-id]');
    if (row) showDetail(row.dataset.cardId);
  });
  tbody.addEventListener('change', (ev) => {
    const input = ev.target;
    const id = input.closest('tr[data-card-id]')?.dataset.cardId;
    if (!id) return;
    if (input.dataset.fld === 'priority') api('card/update', { id, priority: input.value, by: 'owner' });
    if (input.dataset.fld === 'workOrder') {
      input.defaultValue = input.value;
      input.dataset.base = input.value;
      delete input.dataset.conflict;
      api('card/update', { id, workOrder: input.value === '' ? null : Number(input.value), by: 'owner' });
    }
  });
  return wrap;
}

function opsRowHTML(c, milestones, priorities) {
  const title = c.title.length > 46 ? c.title.slice(0, 45) + '…' : c.title;
  const who = c.lane.who === 'owner' ? 'lane-owner' : c.lane.who === 'agent' ? 'lane-agent' : 'lane-none';
  const ms = c.milestoneId ? milestones.get(c.milestoneId) : null;
  return `<tr data-card-id="${esc(c.id)}">
      <td class="num">${ticket(c)}</td>
      <td class="ops__title" title="${esc(c.title)}">${c.phase === 'frozen' ? FROZEN_BADGE + ' ' : ''}${esc(title)}</td>
      <td class="ops__mile">${ms ? `<button class="card__mile" data-mile="${esc(ms.id)}" title="${esc(ms.title)}">${esc(milestoneTag(ms))}</button>` : ''}</td>
      <td><span class="card__lane ${who}"><span class="pip"></span>${esc(c.lane.label)}</span></td>
      <td class="ops__prio"><select data-fld="priority" data-keep="prio:${esc(c.id)}">${priorities.map(p => `<option value="${esc(p)}" ${p === c.priority ? 'selected' : ''}>${esc(p)}</option>`).join('')}</select></td>
      <td class="ops__wo"><input data-fld="workOrder" data-keep="wo:${esc(c.id)}" data-base="${esc(c.workOrder ?? '')}" type="number" min="1" value="${esc(c.workOrder ?? '')}" placeholder="—"></td>
      <td class="num">${esc(dateDay(c.created))}</td>
      <td class="num">${esc(dateDay(c.updated))}</td>
    </tr>`;
}

// ---- card modal ------------------------------------------------------------------
// The board index carries card summaries; the full card always comes from
// /api/card. The modal opens at once (from the last copy seen this session
// when there is one) and the fresh copy replaces it when it lands. Live
// updates refetch the open card and redraw it only when it really changed,
// keeping scroll position and any field the owner is editing. A failed load
// says so inside the modal with a retry; it never sits on "Loading".
const detailCache = new Map();  // card id → last full card seen
let criteriaSort = savedSort('criteria', CRITERIA_SORTS, 'n');
let detailApplied = 0;

async function showDetail(ref) {
  const summary = cardById(ref);
  const id = summary?.id || ref;
  openCard = id;
  const cached = detailCache.get(id);
  if (cached) renderDetail(cached);
  else showDetailMessage(summary ? `Loading #${summary.num} ${summary.title}…` : 'Loading card…');
  await loadDetail(id);
}
// A card named by its number, as move links and text references cite it;
// `crit` scrolls to that exit criterion and marks it.
async function showCardNum(num, crit = null) {
  await showDetail(allCards().find(c => c.num === num)?.id || `#${num}`);
  if (crit == null) return;
  const row = $(`#detail [data-crit-n="${crit}"]`);
  if (!row) return;
  row.classList.add('critrow--target');
  row.scrollIntoView({ block: 'center' });
}
// A criterion blocker ref (`#M`, `#M cK`, `D-…`): a card ref links to the card.
function blockerLink(ref) {
  const num = /^#(\d+)/.exec(ref);
  return num ? `<button class="linkbtn" data-card-num="${esc(num[1])}">${esc(ref)}</button>` : `<b>${esc(ref)}</b>`;
}

function showDetailMessage(text, retry = null) {
  detailShown = null;
  const m = $('#detail');
  m.innerHTML = `<div class="modal__panel"><div class="modal__bar"><span class="card__kind">card</span>
      <button class="modal__x" title="Close (Esc)">×</button></div>
    <div class="modal__body"><p class="prose">${esc(text)}</p>${retry ? '<button class="btn btn--sm" data-retry>Retry</button>' : ''}</div></div>`;
  $('.modal__x', m).addEventListener('click', closeDetail);
  $('[data-retry]', m)?.addEventListener('click', retry);
  m.onclick = (e) => { if (e.target === m) closeDetail(); };
  m.hidden = false; $('#scrim').hidden = false;
}

async function loadDetail(id) {
  const ticket = ++detailRequest;
  try {
    const r = await fetch(`/api/card?id=${encodeURIComponent(id)}&live=1`);
    const payload = await r.json().catch(() => ({}));
    if (openCard !== id || ticket < detailApplied) return;
    if (r.status === 404) return showDetailMessage('This card no longer exists.');
    if (!r.ok || !payload.card) throw new Error(payload.message || `request failed (${r.status})`);
    detailApplied = ticket;
    const card = payload.card;
    detailCache.set(card.id, card);
    if (detailShown?.id === card.id && detailShown.json === JSON.stringify(card)) return;
    renderDetailKeeping(card);
  } catch (err) {
    if (openCard !== id || ticket < detailApplied) return;
    if (detailShown?.id === id) return;   // keep showing the copy we have; the next update retries
    showDetailMessage(`This card could not load: ${err.message}`, () => showDetail(id));
  }
}

function refreshDetail() {
  if (openCard && !$('#detail').hidden) loadDetail(openCard);
}

function renderDetailKeeping(card) {
  const m = $('#detail');
  const same = detailShown?.id === card.id;
  const top = same ? ($('.modal__panel', m)?.scrollTop ?? 0) : 0;
  redrawKeeping(m, () => renderDetail(card));
  if (same) $('.modal__panel', m).scrollTop = top;
}

function renderDetail(c) {
  if (!c) return closeDetail();
  openCard = c.id;
  detailShown = { id: c.id, json: JSON.stringify(c) };
  const id = c.id;
  const m = $('#detail');
  const phase = safePhase(c.phase);
  const phaseText = phaseLabel(phase);
  const sel = (k, opts, cur) => `<select data-fld="${k}">${opts.map(o => `<option value="${esc(o)}" ${o === cur ? 'selected' : ''}>${esc(o)}</option>`).join('')}</select>`;
  const acceptanceBallot = openAcceptanceBallot(c);
  const media = evidenceMedia(c, acceptanceBallot);
  const { waitingOnAgent, capturePending } = acceptanceReadiness(c, acceptanceBallot);
  // Owner CTA only for needsAcceptance visual/UX cards. Bare verify is agent work.
  const cta = phase === 'frozen' ? `<button class="btn btn--red" id="cta-unfreeze">Unfreeze — start work</button>`
    : (phase === 'verify' && c.needsAcceptance) ? `<button class="btn btn--red" id="cta-done" ${waitingOnAgent || capturePending ? 'disabled' : ''}>${waitingOnAgent ? 'Waiting for agent criteria' : capturePending ? 'Capture pending' : 'Accept — looks right'}</button>` : '';
  m.innerHTML = `<div class="modal__panel">
    <div class="modal__bar">
      ${c.workOrder != null ? `<span class="order">${esc(c.workOrder)}</span>` : ''}
      <span class="num" style="color:var(--ink)">${ticket(c)}</span>
      <span class="prio prio-${esc(c.priority)}">${esc(c.priority)}</span>
      <span class="card__kind">${esc(c.kind)} · ${esc(phaseText)}</span>
      <span class="card__lane ${c.lane.who === 'owner' ? 'lane-owner' : c.lane.who === 'agent' ? 'lane-agent' : 'lane-none'}"><span class="pip"></span>${esc(c.lane.label)}</span>
      <button class="modal__x" title="Close (Esc)">×</button></div>
    <div class="modal__body">
      <h2 class="modal__title" contenteditable="plaintext-only" data-fld="title" data-keep="fld:title" data-base="${esc(c.title)}">${esc(c.title)}</h2>
      <p class="card__dates">created ${esc(dateDay(c.created))} · edited ${esc(dateDay(c.updated))}</p>
      ${cta ? `<div class="modal__cta">${cta}</div>` : ''}
      ${c.needsAcceptance ? capturedEvidence(media) : ''}
      <div class="fields">
        <div class="fld"><div class="fld__k">Stage</div><select data-fld="phase">${S.phases.map(p => `<option value="${esc(p.id)}" ${p.id === phase ? 'selected' : ''}>${esc(p.label)}</option>`).join('')}</select></div>
        <div class="fld"><div class="fld__k">Track</div>${sel('track', CFG().tracks || ['epoch', 'sidequest'], c.track)}</div>
        <div class="fld"><div class="fld__k">${esc(TERM('epoch', 'Epoch'))}</div><select data-fld="epoch"><option value="">—</option>${S.epochs.map(e => `<option value="${esc(e.id)}" ${e.id === c.epoch ? 'selected' : ''}>${esc(epochLabel(e))}</option>`).join('')}</select></div>
        <div class="fld"><div class="fld__k">${esc(TERM('milestone', 'Milestone'))}</div><select data-fld="milestoneId"><option value="">—</option>${S.milestones.filter(x => (!c.epoch || x.epochId === c.epoch) && (x.status !== 'retired' || x.id === c.milestoneId)).map(x => `<option value="${esc(x.id)}" ${x.id === c.milestoneId ? 'selected' : ''}>${esc(x.title)}${x.status === 'retired' ? ' (retired)' : ''}</option>`).join('')}</select></div>
        <div class="fld"><div class="fld__k">Priority</div>${sel('priority', CFG().priorities || ['P0', 'P1', 'P2', 'P3'], c.priority)}</div>
        <div class="fld"><div class="fld__k">Kind</div>${sel('kind', CFG().kinds || ['task', 'feature', 'idea', 'bug'], c.kind)}</div>
        <div class="fld"><div class="fld__k">Work order</div><input data-fld="workOrder" data-keep="fld:workOrder" data-base="${esc(c.workOrder ?? '')}" type="number" min="1" value="${esc(c.workOrder ?? '')}" placeholder="—"></div>
      </div>
      <div class="fld" style="margin-bottom:16px"><div class="fld__k">Plan</div><input data-fld="plan" data-keep="fld:plan" data-base="${esc(c.plan || '')}" value="${esc(c.plan || '')}" placeholder="— (agents fill this in the plan lane)"></div>
      <div class="modal__h">Description</div>
      <div class="prose" contenteditable="plaintext-only" data-fld="body" data-keep="fld:body" data-base="${esc(c.body || '')}">${md(c.body)}</div>
      <div class="modal__h">Exit criteria <span class="prose">Workers return a receipt. After integrated proof, the orchestrator marks each row met and closes the card.</span> <label class="crit__flag"><input type="checkbox" id="needs-acceptance" ${c.needsAcceptance ? 'checked' : ''}> needs owner visual/UX check</label>
        <select id="crit-sort" class="crit__sort" aria-label="Sort criteria">${sortOptions(CRITERIA_SORTS, criteriaSort)}</select>${sortDirButton('crit-direction', criteriaSort)}</div>
      <div id="m-criteria"></div>
      <div class="modal__h">Decisions</div><div id="m-decisions"></div>
      <div class="modal__h">Notes &amp; questions</div><div id="m-q"></div>
      <div class="modal__h">Log</div>
      <ul class="log">${c.log.map(l => `<li><time>${esc(l.at)}</time>${l.by ? `<span class="by">${esc(l.by)}</span>` : ''}<span>${links(esc(l.text))}</span></li>`).join('') || '<li><span>No entries.</span></li>'}</ul>
      <details class="timeline" data-keep-toggle="history:${esc(c.id)}"><summary class="modal__h">History</summary><ul class="log" id="m-history"><li><span>Loading…</span></li></ul></details>
      <div class="modal__danger"><button class="btn btn--danger btn--sm" id="del-card">Delete card</button></div>
    </div></div>`;

  const dd = $('#m-decisions', m);
  const decisions = ownerDecisions(c.decisions);
  if (!decisions.length) dd.appendChild(el(`<p class="prose">No decisions on this card.</p>`));
  for (const de of decisions) {
    const box = el(`<div class="decrow">
        <div class="decrow__head"><span class="decrow__id">${esc(de.id)}</span>
          <span class="card__lane ${de.status === 'ratified' ? 'lane-agent' : 'lane-owner'}">${de.status === 'ratified' ? '✓ ' + esc(de.outcome) : 'to decide'}</span>
          ${de.status === 'ratified'
            ? `<button class="btn btn--ghost btn--sm" style="margin-left:auto" data-reopen>Reopen</button>`
            : `<button class="btn btn--red btn--sm" style="margin-left:auto" data-focus>Decide</button>`}</div>
        <div class="prose" style="font-size:13px">${esc(de.title)}</div>
        <div class="decrow__opts">${(de.options || []).map(o => `<button class="opt-pill ${de.outcome === o.key ? 'win' : ''}" data-opt="${esc(o.key)}" ${de.group === 'acceptance' && o.key === 'accept' && !(de.visualMedia || []).length ? 'disabled title="Capture pending"' : ''}>${esc(o.key)} · ${esc(o.name)}</button>`).join('')}</div>
      </div>`);
    $('[data-focus]', box)?.addEventListener('click', () => { closeDetail(); focusAll(de.id); });
    $('[data-reopen]', box)?.addEventListener('click', () => api('clearance/reopen', { decisionId: de.id, by: 'owner' }));
    box.querySelectorAll('[data-opt]').forEach(b => b.addEventListener('click', () => de.group === 'acceptance'
      ? ownerAcceptance(de.id, b.dataset.opt)
      : api('clearance', { decisionId: de.id, outcome: b.dataset.opt, by: 'owner' })));
    dd.appendChild(box);
  }

  const cb = $('#m-criteria', m);
  if (!(c.criteria || []).length) cb.appendChild(el(`<p class="prose">No exit criteria yet.</p>`));
  const setCriteriaSort = (sort) => { criteriaSort = sort; saveSort('criteria', sort); renderDetailKeeping(c); };
  $('#crit-sort', m).addEventListener('change', (ev) => setCriteriaSort(parseSort(ev.target.value, CRITERIA_SORTS)));
  $('#crit-direction', m).addEventListener('click', () => setCriteriaSort(nextSort(criteriaSort, criteriaSort.col, CRITERIA_SORTS)));
  for (const it of sortCriteria(c.criteria, criteriaSort)) {
    const row = el(`<div class="critrow${it.blockedBy && it.status === 'open' ? ' critrow--blocked' : ''}" data-crit-n="${esc(it.n)}">
        <div class="critrow__head"><span class="critrow__n">#${esc(it.n)}</span>
          <span class="critrow__badge critrow__badge--${safeCriterionStatus(it.status)}">${esc(safeCriterionStatus(it.status))}</span>
          ${it.blockedBy ? '<span class="critrow__badge critrow__badge--blocked">blocked</span>' : ''}
          <span style="margin-left:auto">${it.blockedBy ? '<button class="btn btn--ghost btn--sm" data-crit-unblock>Unblock</button>' : ''}
          <button class="btn btn--ghost btn--sm" data-crit-edit>Edit</button>
          <button class="btn btn--ghost btn--sm" data-crit-remove>Remove</button></span></div>
        <div class="critrow__text">${links(esc(it.text))}</div>
        ${it.proof ? `<div class="critrow__proof"><code>${esc(proofCommand(it.proof))}</code></div>` : ''}
        ${it.blockedBy ? `<div class="critrow__moved">waits on ${blockerLink(it.blockedBy)}</div>` : ''}
        ${it.unblockedFrom ? `<div class="critrow__moved">unblocked: ${blockerLink(it.unblockedFrom)} resolved</div>` : ''}
        ${it.movedFrom ? `<div class="critrow__moved">← moved from <button class="linkbtn" data-card-num="${esc(it.movedFrom.card)}">#${esc(it.movedFrom.card)} c${esc(it.movedFrom.n)}</button></div>` : ''}
        ${it.movedTo ? `<div class="critrow__moved">→ moved to <button class="linkbtn" data-card-num="${esc(it.movedTo.card)}">#${esc(it.movedTo.card)} c${esc(it.movedTo.n)}</button></div>` : ''}
        ${it.evidence && !it.movedTo ? `<div class="critrow__ev">${links(esc(it.evidence))}</div>` : ''}
        ${it.metBy || it.verifiedBy ? `<div class="critrow__by">${it.metBy ? `met: ${esc(it.metBy)}` : ''}${it.verifiedBy ? `  verified: ${esc(it.verifiedBy)}` : ''}</div>` : ''}
      </div>`);
    // Editing a met row reopens it on the server: its evidence proved the old wording.
    const text = $('.critrow__text', row);
    const editBtn = $('[data-crit-edit]', row);
    editBtn.addEventListener('click', async () => {
      if (text.isContentEditable) {
        const next = text.innerText.trim();
        text.contentEditable = 'false';
        editBtn.textContent = 'Edit';
        if (next && next !== it.text)
          await api('card/criteria-edit', { id, n: it.n, text: next, reason: 'edited by the owner in the Tower UI', by: 'owner' });
        else text.innerHTML = links(esc(it.text));
        return;
      }
      text.textContent = it.text;
      text.contentEditable = 'plaintext-only';
      editBtn.textContent = 'Save';
      text.focus();
    });
    $('[data-crit-remove]', row).addEventListener('click', async () => {
      if (!confirm(`Remove criterion #${it.n}?\n\n${it.text}`)) return;
      await api('card/criteria-remove', { id, n: it.n, reason: 'removed by the owner in the Tower UI', by: 'owner' });
    });
    $('[data-crit-unblock]', row)?.addEventListener('click', () =>
      api('card/criteria-unblock', { id, n: it.n, reason: 'unblocked by the owner in the Tower UI', by: 'owner' }));
    cb.appendChild(row);
  }
  const critAdd = el(`<div class="qadd"><input data-keep="crit-add" placeholder="Add exit criterion…"><button class="btn btn--red btn--sm">Add</button></div>`);
  const postCrit = async () => {
    const i = $('input', critAdd); const t = i.value.trim(); if (!t) return;
    // Past the soft limit a new row needs a reason, which the card's log keeps.
    const limit = CFG().criteriaSoftLimit;
    const live = (c.criteria || []).filter(it => !it.movedTo).length;
    let overLimit;
    if (live + 1 > limit) {
      overLimit = prompt(`Card #${c.num} would hold ${live + 1} criteria, over the soft limit of ${limit}. Split it with \`tower card split\`, or say why it stays one card:`);
      if (!overLimit || !overLimit.trim()) return;
    }
    i.value = '';
    await api('card/criteria-add', { id, text: t, by: 'owner', overLimit });
  };
  $('button', critAdd).addEventListener('click', postCrit);
  $('input', critAdd).addEventListener('keydown', e => { if (e.key === 'Enter') postCrit(); });
  cb.appendChild(critAdd);
  $('#needs-acceptance', m).addEventListener('change', (e) => api('card/update', { id, needsAcceptance: e.target.checked, by: 'owner' }));
  bindCapturedEvidence(m, media);

  const qb = $('#m-q', m);
  for (const q of c.questions) {
    qb.appendChild(el(`<div class="qrow"><div class="qrow__top"><span class="${q.by === 'owner' ? 'qrow__by--owner' : ''}">${esc(q.by)}</span>
        <span>${esc(q.kind)}</span><span>${esc(q.status)}</span>${q.decisionId ? `<span>${esc(q.decisionId)}</span>` : ''}</div>
        <div class="qrow__text">${links(esc(q.text))}</div>
        ${q.answer ? `<div class="qrow__ans"><b>${esc(q.answeredBy || 'agent')}</b> ${links(esc(q.answer))}</div>` : ''}</div>`));
  }
  const qadd = el(`<div class="qadd"><input data-keep="q-add" placeholder="Leave a note or question for an agent…"><button class="btn btn--red btn--sm">Post</button></div>`);
  const post = async () => { const i = $('input', qadd); const t = i.value.trim(); if (!t) return; i.value = ''; await api('question/add', { cardId: id, text: t, kind: 'question', by: 'owner' }); };
  $('button', qadd).addEventListener('click', post);
  $('input', qadd).addEventListener('keydown', e => { if (e.key === 'Enter') post(); });
  qb.appendChild(qadd);

  // The timeline loads when opened, and again on each redraw while open.
  const timeline = $('.timeline', m);
  timeline.addEventListener('toggle', async () => {
    if (!timeline.open) return;
    const r = await fetch(`/api/card/history?id=${encodeURIComponent(id)}`);
    const found = await r.json().catch(() => ({}));
    if (!r.ok) { $('#m-history', m).innerHTML = `<li><span>${esc(found.message || `request failed (${r.status})`)}</span></li>`; return; }
    $('#m-history', m).innerHTML = (found.events || []).map(e => `<li><time>${esc(String(e.at).slice(0, 16).replace('T', ' '))}</time>`
      + `<span class="by">${esc(e.by)}</span><span><b>${esc(e.action)}</b> ${links(esc(e.note))}</span></li>`).join('')
      || '<li><span>No events.</span></li>';
  });

  // Text fields save when the owner leaves them, and only if the owner
  // actually changed them. The description is edited as its stored Markdown
  // source (rendered again on leave), so a click in and out never rewrites it.
  m.querySelectorAll('[data-fld]').forEach(node => {
    const k = node.dataset.fld;
    if (node.tagName === 'SELECT') node.addEventListener('change', () => commit(id, k, node.value));
    else if (node.tagName === 'INPUT') node.addEventListener('change', () => {
      node.defaultValue = node.value;
      node.dataset.base = node.value;
      delete node.dataset.conflict;
      commit(id, k, node.value);
    });
    else {
      node.addEventListener('focus', () => {
        if (k !== 'body' || node.classList.contains('is-raw')) return;
        node.textContent = node.dataset.base;
        node.classList.add('is-raw');
      });
      node.addEventListener('blur', () => {
        if (transplanting) return;
        if (node.dataset.dirty === '1') {
          const text = node.innerText.trim();
          node.dataset.dirty = '';
          node.dataset.base = text;
          delete node.dataset.conflict;
          commit(id, k, text);
        } else if (k === 'body') {
          node.innerHTML = md(node.dataset.base);
          node.classList.remove('is-raw');
        }
      });
    }
  });
  $('.modal__x', m).addEventListener('click', closeDetail);
  $('#del-card', m).addEventListener('click', () => confirmDeleteCard(c));
  $('#cta-unfreeze', m)?.addEventListener('click', () => api('card/update', { id, phase: 'planning', logEntry: 'Unfrozen.', by: 'owner' }));
  $('#cta-done', m)?.addEventListener('click', () => acceptanceBallot
    ? ownerAcceptance(acceptanceBallot.id, 'accept')
    : api('card/update', { id, phase: 'done', logEntry: 'Accepted — closed after visual review.', by: 'owner' }));
  m.onclick = (e) => { if (e.target === m) closeDetail(); };
  m.hidden = false; $('#scrim').hidden = false;
}

// Card delete (owner 2026-10-04). A card with ballots asks first and lists
// every ballot that goes with it; each ratified ballot needs its own tick.
// The owner-action header lets the server attach owner-UI provenance — the
// only way past the ratified-decision guard (agents and the CLI never get it).
async function deleteCardNow(payload) {
  await api('card/delete', payload, { 'x-tower-owner-action': 'delete-card' });
  closeDetail();
}

function confirmDeleteCard(card) {
  const plan = cardDeletePlan(card);
  if (!plan.ballots.length) return deleteCardNow(cardDeletePayload(card)).catch(() => {});
  const what = plan.ballots.length === 1 ? 'its ballot' : `its ${plan.ballots.length} ballots`;
  const dlg = el(`<dialog class="confirm" aria-labelledby="confirm-title">
      <h3 class="confirm__h" id="confirm-title">Delete #${esc(card.num)} and ${what}?</h3>
      <p class="prose">${esc(card.title)}</p>
      <p class="prose">These ballots are deleted with the card. The event log records each one.</p>
      <ul class="confirm__list">${plan.ballots.map(b => `<li>
          <span class="decrow__id">${esc(b.id)}</span>
          <span class="card__lane ${b.ratified ? 'lane-agent' : 'lane-owner'}">${b.ratified ? `ratified · ${esc(b.outcome)}` : esc(b.status)}</span>
          <span class="confirm__t">${esc(b.title)}</span></li>`).join('')}</ul>
      ${plan.ratified.map(rid => `<label class="confirm__check"><input type="checkbox" data-ratified="${esc(rid)}"> also delete ratified decision ${esc(rid)}</label>`).join('')}
      <div class="confirm__actions">
        <button class="btn btn--ghost btn--sm" data-cancel>Cancel</button>
        <button class="btn btn--danger btn--sm" data-go ${plan.ratified.length ? 'disabled' : ''}>Delete card and ${what}</button>
      </div></dialog>`);
  const go = $('[data-go]', dlg);
  const ticked = () => [...dlg.querySelectorAll('[data-ratified]')].filter(x => x.checked).map(x => x.dataset.ratified);
  dlg.querySelectorAll('[data-ratified]').forEach(box => box.addEventListener('change', () => { go.disabled = !cardDeletePayload(card, ticked()); }));
  $('[data-cancel]', dlg).addEventListener('click', () => dlg.close());
  go.addEventListener('click', () => {
    const payload = cardDeletePayload(card, ticked());
    if (!payload) return;
    go.disabled = true;
    // A refusal (e.g. the ballots changed) is already toasted; close so the
    // owner reopens the dialog against the card's current ballots.
    deleteCardNow(payload).catch(() => {}).finally(() => dlg.close());
  });
  // Esc closes only this dialog, not the card behind it.
  dlg.addEventListener('keydown', (e) => { if (e.key === 'Escape') e.stopPropagation(); });
  dlg.addEventListener('close', () => dlg.remove());
  document.body.appendChild(dlg);
  dlg.showModal();
}
const commit = (id, k, v) => {
  let val = v;
  if (['plan', 'milestoneId', 'epoch'].includes(k) && v === '') val = null;
  else if (k === 'workOrder') val = v === '' ? null : Number(v);
  return api('card/update', { id, [k]: val, by: 'owner' });
};
function closeDetail() {
  openCard = null;
  detailShown = null;
  $('#detail').hidden = true; $('#scrim').hidden = true;
  setTimeout(flushPending, 0);
}

// ---- focus mode --------------------------------------------------------------------
function focusAll(startId) {
  const ids = openGenericDecisions().map(d => d.id);
  if (!ids.length) return;
  focusIds = ids; focusIdx = Math.max(0, ids.indexOf(startId)); focusFacet = null; askOpen = false;
  renderFocus();
}
function exitFocus() { focusIds = null; focusShown = null; $('#focus').hidden = true; render(); setTimeout(flushPending, 0); }
function focusGo(delta) { focusIdx = Math.max(0, Math.min(focusIds.length - 1, focusIdx + delta)); focusFacet = null; askOpen = false; renderFocus(); }
const optName = (d, key) => ((d.options || []).find(x => x.key === key) || {}).name || '';
// Current ballots record one adversarial pass; historical records keep the
// passes they were ratified with and render them in this order.
const REVIEW_STAGES = [
  ['base', '●', 'Base'],
  ['boilOcean', '◎', 'Boil the ocean'],
  ['hybrid', '◇', 'Hybrid'],
  ['cooperative', '＋', 'Cooperative'],
  ['beginner', '◌', 'Beginner'],
  ['adversarial', '⚑', 'Adversarial'],
];
function reviewPassesBody(d) {
  if (!d.reviewPasses) {
    return d.hybrid?.synthesis ? `<div class="hybrid"><b>◇ Hybrid pass — ${esc(d.hybrid.result)}:</b> ${esc(d.hybrid.synthesis)}
      ${(d.hybrid.harvest || []).map(x => `<p><b>From ${esc(x.key)}:</b> ${esc(x.aspect || '')} — ${esc(x.use || '')}</p>`).join('')}</div>` : '';
  }
  return `<section class="reviewpasses" aria-label="Ballot review passes">
    ${REVIEW_STAGES.filter(([key]) => d.reviewPasses[key] != null).map(([key, icon, label]) => `<div class="reviewpass reviewpass--${key}">
      <div class="reviewpass__label"><span aria-hidden="true">${icon}</span> ${label} pass</div>
      <p>${esc(d.reviewPasses[key] || '')}</p>
      ${key === 'hybrid' && d.hybrid?.synthesis ? `<div class="reviewpass__detail"><b>Result ${esc(d.hybrid.result)}:</b> ${esc(d.hybrid.synthesis)}
        ${(d.hybrid.harvest || []).map(x => `<p><b>From ${esc(x.key)}:</b> ${esc(x.aspect || '')} — ${esc(x.use || '')}</p>`).join('')}</div>` : ''}
    </div>`).join('')}
  </section>`;
}
function availFacets(d) {
  const f = [];
  if (d.lesson) f.push(['lesson', 'Learn this first']);
  if (d.story) f.push(['story', 'Story']);
  if (d.explainer) f.push(['why', 'Why it matters']);
  if (d.inWild) f.push(['wild', 'In the wild']);
  if ((d.comparisons || []).length) f.push(['langs', 'Elsewhere']);
  if (d.detail) f.push(['detail', 'Q&A']);
  return f;
}
function facetBody(d, fk) {
  if (fk === 'lesson') return `<p>${esc(d.lesson).replace(/\n/g, '<br>')}</p>`;
  if (fk === 'story') return `<p>${esc(d.story)}</p>`;
  if (fk === 'why') return `<p>${esc(d.explainer)}</p>`;
  if (fk === 'wild') return codeBlock(d.inWild);
  if (fk === 'langs') return (d.comparisons || []).map(c => `<div class="cmp"><div class="cmp__head"><span class="cmp__lang">${esc(c.lang)}</span><span class="cmp__note">${esc(c.note || '')}</span></div>${codeBlock(c.code || '')}</div>`).join('');
  if (fk === 'detail') return `<p>${esc(d.detail).replace(/\n/g, '<br>')}</p>`;
  return '';
}
// question state of a ballot: '' | 'open' (awaiting an answer) | 'answered'
function qState(d) {
  const qs = [...(S.questions || []), ...(S.notices?.messages || [])]
    .filter(q => q.cardId === d.cardId && q.decisionId === d.id);
  if (!qs.length) return '';
  return qs.some(q => q.status === 'open') ? 'open' : 'answered';
}
function recordLabel(ids) {
  if (!ids.length) return 'Record decisions';
  if (ids.length === 1) return `Record · ${ids[0]} = ${pick[ids[0]]}`;
  return `Record ${ids.length} decisions`;
}
const displayedOptions = (d) => {
  const options = d.surface?.options || d.options || [];
  if (!d.surface) return options;
  const rec = d.surface.recommendation?.rec ?? d.rec;
  return [...options].sort((a, b) => a.key === rec ? -1 : b.key === rec ? 1 : 0);
};
function surfaceDeck(d, c, chosen) {
  const surface = d.surface;
  const gist = surface.gist;
  const rec = surface.recommendation?.rec ?? d.rec ?? '';
  const options = displayedOptions(d);
  const trio = surface.trio || {};
  const current = trio.current || {};
  const wild = trio.wild || {};
  const lineLength = (source) => String(source ?? '').split('\n')
    .reduce((max, line) => Math.max(max, line.length), 0);
  const trioSide = lineLength(current.code) <= 72 && lineLength(wild.code) <= 72;
  const note = (value) => esc(value || '').replace(/\n/g, '<br>');
  const bulletList = (items) => {
    const values = Array.isArray(items) ? items : [];
    return values.length
      ? `<ul>${values.map(item => `<li>${esc(lossText(item) || '')}</li>`).join('')}</ul>`
      : '<div class="surface__none">none recorded</div>';
  };
  const optionHtml = options.map((o, idx) => {
    const legacy = (d.options || []).find(x => x.key === o.key) || {};
    const technical = o.technical ?? legacy.technical;
    const proposed = o.proposed?.code ?? legacy.code ?? '';
    return `<div class="opt${chosen === o.key ? ' sel' : ''}${o.key === rec ? ' opt--recommended' : ''}">
        <button class="opt__h" type="button" data-opt="${esc(o.key)}"><span class="opt__num">${idx + 1}</span><span class="opt__name">${esc(o.key)} — ${esc(o.name)}</span>
          ${o.key === rec ? '<span class="opt__rec">recommended</span>' : ''}<span class="opt__check">✓ chosen</span></button>
        <div class="opt__gist">${esc(o.gist || '')}</div>
        <div class="opt__columns">
          <div class="opt__col"><div class="surface__colhead">Gains</div>${bulletList(o.gains)}</div>
          <div class="opt__col"><div class="surface__colhead">Losses</div>${bulletList(o.losses)}</div>
        </div>
        <div class="opt__code"><div class="opt__code-label">Proposed · ${esc(o.key)}</div>${codeBlock(proposed)}</div>
        ${technical ? `<details class="opt__technical"><summary>Technical details</summary><div>${esc(technical).replace(/\n/g, '<br>')}</div></details>` : ''}
      </div>`;
  }).join('');
  const facets = availFacets(d);
  const fullBallot = `<details class="fullballot">
      <summary>Full ballot</summary>
      ${facets.length ? `<div class="facets" id="f-facets">${facets.map(([fk, label]) => `<button class="facet${fk === focusFacet ? ' on' : ''}" data-fk="${fk}">${esc(label)}</button>`).join('')}</div><div class="facetbody" id="f-facetbody">${facetBody(d, focusFacet)}</div>` : ''}
      ${reviewPassesBody(d)}
    </details>`;
  const recommendation = surface.recommendation || {};
  const recOption = options.find(o => o.key === rec)
    || (d.options || []).find(o => o.key === rec)
    || {};
  const whyNot = Array.isArray(recommendation.whyNot) ? recommendation.whyNot : [];
  return `<h2 class="fdeck__gist">${esc(gist)}</h2>
    <p class="fdeck__lesson">${note(surface.lesson)}</p>
    <div class="trio${trioSide ? ' trio--side' : ''}">
      <section class="trio__pane">
        <div class="trio__head"><b>Current</b></div>
        <div class="trio__note">${note(current.note)}</div>
        ${codeBlock(current.code || '')}
      </section>
      <section class="trio__pane">
        <div class="trio__head"><b>In the wild</b><span class="chip">${esc(wild.lang || '')}</span></div>
        <div class="trio__note">${note(wild.note)}</div>
        ${codeBlock(wild.code || '')}
      </section>
    </div>
    <div class="optslabel">Choose one
      ${(options.length >= 2) ? `<button class="btn btn--ghost btn--sm" id="f-compare" style="margin-left:10px;text-transform:none;letter-spacing:0">${focusCompare ? '☰ Stack' : '⇆ Compare'}</button>` : ''}</div>
    <div class="opts ${focusCompare ? 'opts--compare' : ''}" id="f-opts">${optionHtml}</div>
    <div class="recline">
      <b>Recommendation:</b> ${esc(rec)} · ${esc(recOption.name || '')}
      <p class="recline__why"><b>Why:</b> ${esc(recommendation.why || '')}</p>
      <div class="recline__columns">
        <div class="recline__col"><div class="surface__colhead">Gains</div>${bulletList(recommendation.gains)}</div>
        <div class="recline__col"><div class="surface__colhead">Losses</div>${bulletList(recommendation.losses)}</div>
      </div>
      ${whyNot.map(x => `<p class="recline__why-not"><b>Why not ${esc(x.key)}:</b> ${esc(x.reason || '')}</p>`).join('')}
      <p class="recline__tradeoff"><b>Tradeoff:</b> ${esc(recommendation.tradeoff || '')}</p>
    </div>
    ${fullBallot}`;
}
// Live updates redraw focus mode only when the ballot on screen changed (or
// left the open set), keeping scroll, comment, and question drafts.
let focusShown = null;
function focusSignature() {
  const d = S.decisions.find(x => x.id === focusIds?.[focusIdx]);
  return d ? JSON.stringify([d, questionsFor(d.cardId).filter(q => q.decisionId === d.id)]) : null;
}
function refreshFocus() {
  if (focusSignature() === focusShown) return;
  redrawKeeping($('#focus'), renderFocus);
}
function renderFocus() {
  const f = $('#focus');
  focusIds = (focusIds || []).filter(id => S.decisions.some(d => d.id === id && !d.draft && d.status !== 'ratified'));
  if (!focusIds.length) return exitFocus();
  focusIdx = Math.max(0, Math.min(focusIdx, focusIds.length - 1));
  const d = S.decisions.find(x => x.id === focusIds[focusIdx]);
  if (!d) return exitFocus();
  const c = cardById(d.cardId);
  const chosen = pick[d.id] ?? null;
  const pickedIds = focusIds.filter(id => pick[id]);
  const facets = availFacets(d);
  if (!focusFacet || !facets.some(([fk]) => fk === focusFacet)) focusFacet = facets.length ? facets[0][0] : null;
  const qs = questionsFor(d.cardId).filter(q => q.decisionId === d.id);
  const surfaceHtml = d.surface ? surfaceDeck(d, c, chosen) : '';

  f.innerHTML = `
    <div class="focustop">
      <span class="focustop__ctr">${focusIdx + 1} / ${focusIds.length}</span>
      <div class="dots" id="f-dots">${focusIds.map((id, i) => {
        const st = qState(S.decisions.find(x => x.id === id) || {});
        const note = st === 'open' ? ' — question awaiting answer' : st === 'answered' ? ' — question answered' : '';
        return `<button class="dot${i === focusIdx ? ' cur' : ''}${pick[id] ? ' picked' : ''}${st ? ' q-' + st : ''}" data-i="${i}" title="${esc(id + note)}"></button>`;
      }).join('')}</div>
      <div class="focus__nav">
        <button class="btn btn--sm" id="f-prev" ${focusIdx === 0 ? 'disabled' : ''}>←</button>
        <button class="btn btn--sm" id="f-next" ${focusIdx === focusIds.length - 1 ? 'disabled' : ''}>→</button>
        <button class="btn btn--sm" id="f-close">Esc</button>
      </div>
    </div>
    <div class="focusscroll" data-keep-scroll="focus"><div class="fdeck${d.surface ? ' fdeck--surface' : ''}">
      ${renderBallotIntro(d, c, qState(d))}
      ${d.surface ? surfaceHtml : `
      <div class="fdeck__gist">${esc(d.gist || d.title)}</div>
      ${d.gist ? `<div class="fdeck__title">${esc(d.title)}</div>` : ''}
      ${facets.length ? `<div class="facets" id="f-facets">${facets.map(([fk, l]) => `<button class="facet${fk === focusFacet ? ' on' : ''}" data-fk="${fk}">${esc(l)}</button>`).join('')}</div><div class="facetbody" id="f-facetbody">${facetBody(d, focusFacet)}</div>` : ''}
      <div class="optslabel">Choose one
        ${(d.options || []).length >= 2 ? `<button class="btn btn--ghost btn--sm" id="f-compare" style="margin-left:10px;text-transform:none;letter-spacing:0">${focusCompare ? '☰ Stack' : '⇆ Compare'}</button>` : ''}</div>
      <div class="opts ${focusCompare ? 'opts--compare' : ''}" id="f-opts"></div>
      ${reviewPassesBody(d)}
      ${d.rec ? `<div class="recline"><b>Recommendation:</b> ${esc(d.rec)}${optName(d, d.rec) ? ' — ' + esc(optName(d, d.rec)) : ''}
        ${d.recommendation?.why ? `<p><b>Why this wins:</b> ${esc(d.recommendation.why)}</p>` : ''}
        ${(d.recommendation?.whyNot || []).map(x => `<p class="recline__why-not"><b>Why not ${esc(x.key)}:</b> ${esc(x.reason || '')}</p>`).join('')}
        ${Array.isArray(d.recommendation?.losses) && d.recommendation.losses.length ? `<p><b>Losses:</b> ${d.recommendation.losses.map(x => esc(lossText(x))).join('; ')}</p>` : ''}
        ${d.recommendation?.tradeoff ? `<p><b>Accepted tradeoff:</b> ${esc(d.recommendation.tradeoff)}</p>` : ''}</div>` : ''}
      `}
      <textarea class="fcomment" id="f-comment" data-keep="f-comment:${esc(d.id)}" placeholder="Comment (optional) — recorded with your decision">${esc(d.comment || '')}</textarea>
      <div class="deck-actions">
        ${chosen ? `<button class="btn btn--ghost btn--sm" id="f-clear">✕ Clear choice</button>` : ''}
        <button class="btn btn--ghost btn--sm" id="f-ask">${askOpen ? 'Close' : '✎ Ask a question'}</button>
      </div>
      ${askOpen ? `<div class="askbox"><div class="askbox__h">Ask the agents about <b>${esc(d.id)}</b> — saved to this ballot, no decision recorded</div>
        <textarea id="f-askt" data-keep="f-askt:${esc(d.id)}" placeholder="e.g. add a comparison, or rework option B around streaming…"></textarea>
        <button class="btn btn--amber btn--sm" id="f-asksend">Send to agents</button></div>` : ''}
      ${qs.length ? `<div class="fqs">${qs.map(q => `<div class="qrow"><div class="qrow__top"><span class="${q.by === 'owner' ? 'qrow__by--owner' : ''}">${esc(q.by)}</span><span>${esc(q.kind)}</span><span>${esc(q.status)}</span></div><div class="qrow__text">${esc(q.text)}</div>${q.answer ? `<div class="qrow__ans"><b>${esc(q.answeredBy || 'agent')}</b> ${esc(q.answer)}</div>` : ''}</div>`).join('')}</div>` : ''}
    </div></div>
    <div class="focusnav"><div class="focusnav__inner">
      <span class="focusnav__kbd"><b>1–9</b> pick · <b>←/→</b> move · <b>Enter</b> record · <b>Esc</b> close</span>
      <span class="focusnav__spacer"></span>
      <button class="btn btn--red" id="f-record" ${pickedIds.length ? '' : 'disabled'}>${esc(recordLabel(pickedIds))}</button>
    </div></div>`;

  const opts = $('#f-opts', f);
  const bindOption = (o, node) => {
    $('.opt__h', node).addEventListener('click', () => { if (pick[d.id] === o.key) delete pick[d.id]; else pick[d.id] = o.key; updateChoice(); });
  };
  if (d.surface) {
    const display = displayedOptions(d);
    opts.querySelectorAll('.opt').forEach((node, idx) => { if (display[idx]) bindOption(display[idx], node); });
  } else {
    (d.options || []).forEach((o, idx) => {
      const node = el(`<div class="opt${chosen === o.key ? ' sel' : ''}">
          <button class="opt__h"><span class="opt__num">${idx + 1}</span><span class="opt__name">${esc(o.key)} — ${esc(o.name)}</span>
            ${o.key === d.rec ? '<span class="opt__rec">recommended</span>' : ''}<span class="opt__check">✓ chosen</span></button>
          ${o.detail ? `<div class="opt__detail">${esc(o.detail)}</div>` : ''}
          ${o.technical ? `<details class="opt__technical"><summary>Technical details</summary><div>${esc(o.technical).replace(/\n/g, '<br>')}</div></details>` : ''}
          ${o.code ? `<div class="opt__code">${codeBlock(o.code)}</div>` : ''}</div>`);
      bindOption(o, node);
      opts.appendChild(node);
    });
  }

  $('#f-dots', f).querySelectorAll('.dot').forEach(dot => dot.addEventListener('click', () => { focusIdx = +dot.dataset.i; focusFacet = null; askOpen = false; renderFocus(); }));
  $('#f-facets', f)?.querySelectorAll('.facet').forEach(b => b.addEventListener('click', () => {
    focusFacet = b.dataset.fk;
    $('#f-facets', f).querySelectorAll('.facet').forEach(x => x.classList.toggle('on', x.dataset.fk === focusFacet));
    $('#f-facetbody', f).innerHTML = facetBody(d, focusFacet);
  }));
  // A report link opens that document in the docs view.
  f.querySelectorAll('a[data-doc-path]').forEach(a => a.addEventListener('click', (event) => {
    event.preventDefault();
    const path = a.dataset.docPath;
    exitFocus();
    docsSel = { kind: 'doc', path };
    docsBrowse = false;
    go('docs');
  }));
  $('#f-prev', f).onclick = () => focusGo(-1);
  $('#f-next', f).onclick = () => focusGo(1);
  $('#f-close', f).onclick = exitFocus;
  $('#f-compare', f)?.addEventListener('click', () => { focusCompare = !focusCompare; redrawKeeping(f, renderFocus); });
  $('#f-clear', f)?.addEventListener('click', () => { delete pick[d.id]; updateChoice(); });
  $('#f-ask', f).onclick = () => { askOpen = !askOpen; redrawKeeping(f, renderFocus); };
  $('#f-asksend', f)?.addEventListener('click', async () => {
    // The board view omits done cards, so a ballot whose card is closed has no
    // `c` here; the store still holds that card, so ask through the ballot's own
    // cardId instead of dropping the question silently.
    const t = $('#f-askt', f).value.trim(); if (!t) return; askOpen = false;
    await api('question/add', { cardId: d.cardId, decisionId: d.id, text: t, kind: 'question', by: 'owner' });
  });
  $('#f-record', f)?.addEventListener('click', recordBatch);
  focusShown = focusSignature();
  f.hidden = false;
}
function updateChoice() {
  const f = $('#focus'); const d = S.decisions.find(x => x.id === focusIds[focusIdx]); if (!d) return;
  const chosen = pick[d.id] ?? null;
  const pickedIds = focusIds.filter(id => pick[id]);
  const options = displayedOptions(d);
  $('#f-opts', f).querySelectorAll('.opt').forEach((node, i) => node.classList.toggle('sel', (options[i] || {}).key === chosen));
  $('#f-dots', f).querySelectorAll('.dot').forEach((dot, i) => dot.classList.toggle('picked', !!pick[focusIds[i]]));
  const rec = $('#f-record', f);
  if (rec) { rec.disabled = !pickedIds.length; rec.textContent = recordLabel(pickedIds); }
  const actions = $('.deck-actions', f); let clr = $('#f-clear', f);
  if (chosen && !clr && actions) {
    clr = el(`<button class="btn btn--ghost btn--sm" id="f-clear">✕ Clear choice</button>`);
    clr.addEventListener('click', () => { delete pick[d.id]; updateChoice(); });
    actions.prepend(clr);
  } else if (!chosen && clr) clr.remove();
}
async function recordBatch() {
  const pickedIds = focusIds.filter(id => pick[id]);
  if (!pickedIds.length) return;
  const currentId = focusIds[focusIdx];
  const comment = $('#f-comment')?.value.trim();
  await api('clearance/batch', { by: 'owner', decisions: pickedIds.map(id => ({ decisionId: id, outcome: pick[id], comment: id === currentId && comment ? comment : undefined })) });
  pickedIds.forEach(id => delete pick[id]);
  const prevIdx = focusIds.indexOf(currentId);
  focusIds = focusIds.filter(id => S.decisions.some(x => x.id === id && !x.draft && x.status !== 'ratified'));
  focusIdx = Math.max(0, Math.min(prevIdx < 0 ? focusIdx : prevIdx, focusIds.length - 1));
  focusFacet = null; askOpen = false;
  toast(`recorded ${pickedIds.length} decision${pickedIds.length > 1 ? 's' : ''}`);
  if (!focusIds.length) return exitFocus();
  renderFocus();
}

// ---- Docs tab (Markdown + HTML reports + pinned scratchpad) -------------------
let docsCache = null;   // { scratch, sections }
let docsSel = null;     // { kind:'scratch'|'doc', path? }
let docsDirty = false;
let docsMode = 'compose'; // 'compose' | 'source'
let docsOpen = {};      // section id → bool (every section collapsed until opened)
let docsDraft = null;   // { key, body } preserved across mode toggles
let docsBrowse = false; // mobile: file browser and reader are separate views
let docsTypeFilter = 'all'; // 'all' | 'md' | 'html'
let docsOpenRequest = 0; // discard stale detail fetches and report media reads
const docsKey = (sel) => sel?.kind === 'scratch' ? 'scratch' : (sel?.path || '');
const setDocsBrowse = (open) => {
  docsBrowse = open;
  $('.docs')?.classList.toggle('docs--browse', open);
};
const docsKindLabel = (f) => f?.format === 'html' ? 'HTML' : 'MD';
const docsFileName = (f, { scratch = false } = {}) => {
  if (scratch) return 'owner-scratch.md';
  const path = String(f?.path || '');
  return path.slice(path.lastIndexOf('/') + 1) || 'Untitled';
};
const docsCreatedDate = (f) => dateDay(f?.created);
const docsTypeMatches = (f) => docsTypeFilter === 'all'
  || (docsTypeFilter === 'html' ? f?.format === 'html' : f?.format !== 'html');
const docsReportMediaPath = (ref, reportPath) => {
  const value = String(ref || '').trim();
  if (!value || /^(?:[a-z][a-z\d+.-]*:|\/\/)/i.test(value)) return '';
  let target;
  try {
    const base = new URL(String(reportPath || ''), 'https://tower.invalid/');
    target = new URL(value, base);
  } catch {
    return '';
  }
  const path = target.pathname.replace(/^\/+/, '');
  if (!path.startsWith(VISUAL_MEDIA_ROOT)) return '';
  const relative = path.slice(VISUAL_MEDIA_ROOT.length);
  if (!relative || relative.includes('\\')
    || relative.split('/').some(part => !part || part === '.' || part === '..')) return '';
  return VISUAL_MEDIA_ROOT + relative;
};
const docsReportBlobData = (blob, signal) => new Promise((resolve, reject) => {
  const reader = new FileReader();
  let settled = false;
  const finish = (done, value) => {
    if (settled) return;
    settled = true;
    signal?.removeEventListener('abort', abort);
    done(value);
  };
  const abort = () => {
    reader.abort();
    finish(reject, signal?.reason || new DOMException('Aborted', 'AbortError'));
  };
  reader.onload = () => finish(resolve, String(reader.result || ''));
  reader.onerror = () => finish(reject, reader.error || new Error('report media read failed'));
  reader.onabort = () => finish(reject, signal?.reason || new DOMException('Aborted', 'AbortError'));
  if (signal?.aborted) { abort(); return; }
  signal?.addEventListener('abort', abort, { once: true });
  reader.readAsDataURL(blob);
});
const DOCS_REPORT_CSP = [
  "default-src 'none'",
  "base-uri 'none'",
  "connect-src 'none'",
  "form-action 'none'",
  "frame-src 'none'",
  "child-src 'none'",
  "object-src 'none'",
  "img-src data: blob:",
  "media-src data: blob:",
  "font-src data: blob:",
  "style-src 'unsafe-inline'",
  "script-src 'unsafe-inline'",
].join('; ');
function docsReportBridge(path) {
  const reportPath = JSON.stringify(String(path || '')).replace(/</g, '\\u003c');
  return `<script>
(() => {
  const reportPath = ${reportPath};
  const linkPath = (href) => {
    try {
      const base = new URL(reportPath, 'https://tower.invalid/');
      const target = new URL(href, base);
      if (target.origin !== base.origin) return '';
      return target.pathname.replace(/^\\/+/, '');
    } catch {
      return '';
    }
  };
  const fragmentTarget = (href) => {
    let id;
    try { id = decodeURIComponent(href.slice(1)); }
    catch { return null; }
    if (!id) return document.documentElement;
    return [...document.querySelectorAll('[id], [name]')]
      .find(node => node.id === id || node.getAttribute('name') === id) || null;
  };
  document.addEventListener('click', (event) => {
    const target = event.target instanceof Element ? event.target : event.target?.parentElement;
    const link = target?.closest('a[href]');
    if (!link) return;
    const href = (link.getAttribute('href') || '').trim();
    if (href.startsWith('#')) {
      event.preventDefault();
      fragmentTarget(href)?.scrollIntoView({ behavior: 'smooth', block: 'start' });
      return;
    }
    const path = linkPath(href);
    if (!path) { event.preventDefault(); return; }
    event.preventDefault();
    window.parent.postMessage({ type: 'tower-doc-link', path }, '*');
  }, true);
})();
</script>`;
}
async function docsReportSource(body, path, signal) {
  const assets = new Map();
  const tokenFor = (ref) => {
    const asset = docsReportMediaPath(ref, path);
    if (!asset) return ref;
    let token = assets.get(asset);
    if (!token) {
      token = `__TOWER_DOC_MEDIA_${assets.size}__`;
      assets.set(asset, token);
    }
    return token;
  };
  const source = String(body ?? '').replace(/<base\b[^>]*>(?:\s*<\/base>)?/gi, '');
  const report = source
    .replace(/(\b(?:src|poster|data-src|xlink:href)\s*=\s*)(["'])([^"'<>]+)\2/gi, (match, prefix, quote, ref) =>
      `${prefix}${quote}${tokenFor(ref)}${quote}`)
    .replace(/(\b(?:src|poster|data-src|xlink:href)\s*=\s*)([^\s"'<>`]+)/gi, (match, prefix, ref) =>
      `${prefix}${tokenFor(ref)}`)
    .replace(/(\burl\(\s*)(["']?)([^) \t\r\n"'`]+)\2(\s*\))/gi, (match, prefix, quote, ref, suffix) =>
      `${prefix}${quote}${tokenFor(ref)}${suffix}`);
  const data = new Map();
  for (const [asset, token] of assets) {
    if (signal?.aborted) throw signal.reason || new DOMException('Aborted', 'AbortError');
    const response = await fetch(mediaUrl(asset), { signal });
    if (!response.ok) throw new Error(`Docs report media failed (${response.status})`);
    data.set(token, await docsReportBlobData(await response.blob(), signal));
  }
  let rewritten = report;
  for (const [token, value] of data) rewritten = rewritten.split(token).join(value);
  const csp = `<meta http-equiv="Content-Security-Policy" content="${esc(DOCS_REPORT_CSP)}">`;
  const bridge = docsReportBridge(path);
  return `<!doctype html><html><head>${csp}${bridge}</head><body>${rewritten}</body></html>`;
}
let docsReportFrame = null;
let docsReportAbort = null;
window.addEventListener('message', (event) => {
  if (VIEW !== 'docs' || !docsReportFrame || event.origin !== 'null' || event.source !== docsReportFrame.contentWindow) return;
  const message = event.data;
  if (!message || message.type !== 'tower-doc-link' || typeof message.path !== 'string') return;
  const path = message.path.replace(/^\/+/, '');
  const allowed = (docsCache?.sections || []).some(sec => (sec.files || []).some(file => file.path === path));
  if (!allowed) return;
  openDocsFile({ kind: 'doc', path });
});
const syncDocsSelection = () => {
  const side = $('#docs-side');
  if (!side) return;
  side.querySelectorAll('.docs__item').forEach((button) => {
    const on = button.dataset.docsKind === 'scratch'
      ? docsSel?.kind === 'scratch'
      : docsSel?.kind === 'doc' && docsSel.path === button.dataset.docsPath;
    button.classList.toggle('on', on);
    if (on) button.setAttribute('aria-current', 'page');
    else button.removeAttribute('aria-current');
  });
};

function docsFileButton(f, { scratch = false } = {}) {
  const on = scratch
    ? docsSel?.kind === 'scratch'
    : docsSel?.kind === 'doc' && docsSel.path === f.path;
  const pathAttr = scratch ? '' : ` data-docs-path="${esc(f.path)}"`;
  const currentAttr = on ? ' aria-current="page"' : '';
  const kind = docsKindLabel(f);
  const kindClass = kind === 'HTML' ? ' docs__kind--html' : ' docs__kind--md';
  const b = el(`<button class="docs__item${scratch ? ' docs__item--scratch' : ''}${on ? ' on' : ''}" data-docs-kind="${scratch ? 'scratch' : 'doc'}"${pathAttr}${currentAttr} type="button">
      <b>${esc(docsFileName(f, { scratch }))}</b>
      <span class="docs__kind${kindClass}">${kind}</span>
      <time class="docs__date" datetime="${esc(f?.created || '')}">${esc(docsCreatedDate(f))}</time>
    </button>`);
  b.addEventListener('click', () => openDocsFile(scratch ? { kind: 'scratch' } : { kind: 'doc', path: f.path }));
  return b;
}

const docsGet = async (qs = '', signal) => {
  const r = await fetch('/api/docs' + qs, signal ? { signal } : undefined);
  if (!r.ok) { const j = await r.json().catch(() => ({})); throw new Error(j.message || 'docs fetch failed'); }
  return r.json();
};
const docsPost = async (route, payload) => {
  const r = await fetch('/api/docs/' + route, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(payload || {}) });
  const j = await r.json().catch(() => ({}));
  if (!r.ok || j.ok === false) { toast(j.message || `docs ${route} failed`, true); throw new Error(j.message || route); }
  return j.result;
};

async function loadDocsIndex() {
  docsCache = await docsGet();
  if (VIEW === 'docs') renderChrome();
}

async function viewDocs() {
  const v = $('#view');
  if (!docsCache) {
    v.innerHTML = `<div class="viewhead"><h1 class="h1">Docs</h1><span class="viewhead__sub">Loading…</span></div>`;
    try { await loadDocsIndex(); } catch (e) { v.innerHTML = `<div class="empty"><div>Docs Load Failed: ${esc(e.message)}</div></div>`; return; }
  }
  const sections = docsCache.sections || [];
  v.innerHTML = `<div class="viewhead"><h1 class="h1">Docs</h1>
      <span class="viewhead__sub">Scratchpad, Markdown Notes &amp; HTML Reports Under Docs/</span>
      <div class="viewhead__actions docs__types" role="group" aria-label="File type">
        <button class="btn btn--ghost btn--sm" data-docs-type="all" aria-pressed="${docsTypeFilter === 'all'}">All</button>
        <button class="btn btn--ghost btn--sm" data-docs-type="md" aria-pressed="${docsTypeFilter === 'md'}">MD</button>
        <button class="btn btn--ghost btn--sm" data-docs-type="html" aria-pressed="${docsTypeFilter === 'html'}">HTML</button>
      </div>
    </div>
    <div class="docs${docsBrowse ? ' docs--browse' : ''}">
      <aside class="docs__side" id="docs-side"></aside>
      <section class="docs__main" id="docs-main"><div class="empty"><div class="empty__glyph">✎</div><div>Pick a file to read or edit.</div></div></section>
    </div>`;

  v.querySelectorAll('[data-docs-type]').forEach((button) => {
    button.addEventListener('click', () => {
      const next = button.dataset.docsType;
      if (!['all', 'md', 'html'].includes(next) || next === docsTypeFilter) return;
      docsTypeFilter = next;
      viewDocs();
    });
  });

  const side = $('#docs-side');
  const sc = docsCache.scratch;
  side.appendChild(el(`<div class="docs__label">Scratchpad</div>`));
  side.appendChild(docsFileButton(sc || { title: 'Owner scratch' }, { scratch: true }));

  for (const sec of sections) {
    const files = (sec.files || []).filter(docsTypeMatches);
    const open = docsOpen[sec.id] ?? false;
    const head = el(`<button class="docs__sec" type="button" aria-expanded="${open}">
      <span class="docs__chev">${open ? '▾' : '▸'}</span>
      <span>${esc(sec.label)}</span>
      <span class="docs__sec-n">${files.length}</span>
      <span class="docs__sec-add" data-add="${esc(sec.id)}" title="New file">+</span>
    </button>`);
    head.addEventListener('click', (ev) => {
      if (ev.target.closest('[data-add]')) return;
      docsOpen[sec.id] = !open;
      viewDocs();
    });
    $('[data-add]', head)?.addEventListener('click', async (ev) => {
      ev.stopPropagation();
      const title = prompt(`New ${sec.label.slice(0, -1).toLowerCase()} title`);
      if (!title) return;
      const n = await docsPost('add', { section: sec.id, title, body: `# ${title}\n\n` });
      await loadDocsIndex();
      docsSel = { kind: 'doc', path: n.path };
      await viewDocs();
      await openDocsFile(docsSel);
    });
    side.appendChild(head);
    if (!open) continue;
    const wrap = el('<div class="docs__files"></div>');
    if (!files.length) wrap.appendChild(el(`<div class="docs__empty">Empty</div>`));
    for (const f of files) wrap.appendChild(docsFileButton(f));
    side.appendChild(wrap);
  }

  if (docsSel?.kind === 'scratch') await openDocsFile(docsSel, { keepBrowse: docsBrowse });
  else if (docsSel?.kind === 'doc') await openDocsFile(docsSel, { keepBrowse: docsBrowse });
  else await openDocsFile({ kind: 'scratch' });
}

async function openDocsFile(sel, { keepDraft = false, keepBrowse = false } = {}) {
  const request = ++docsOpenRequest;
  docsReportAbort?.abort();
  const reportAbort = new AbortController();
  docsReportAbort = reportAbort;
  docsSel = sel;
  docsReportFrame = null;
  syncDocsSelection();
  let n;
  try {
    n = sel.kind === 'scratch'
      ? await docsGet('?scratch=1', reportAbort.signal)
      : await docsGet('?path=' + encodeURIComponent(sel.path), reportAbort.signal);
  } catch (e) {
    if (request === docsOpenRequest) toast(e.message, true);
    return;
  }
  if (request !== docsOpenRequest) return;
  if (keepDraft && docsDraft && docsDraft.key === docsKey(sel)) {
    n = { ...n, body: docsDraft.body, revision: docsDraft.base ?? n.revision };
  } else {
    docsDirty = false;
    docsDraft = null;
  }
  if (request !== docsOpenRequest) return;
  const main = $('#docs-main');
  if (!main) return;

  const filename = docsFileName(n, { scratch: sel.kind === 'scratch' });
  const kind = docsKindLabel(n);
  if (sel.kind === 'doc' && kind === 'HTML') {
    let source;
    try {
      source = await docsReportSource(n.body, n.path || sel.path, reportAbort.signal);
    } catch (e) {
      if (request === docsOpenRequest && !reportAbort.signal.aborted) toast(e.message, true);
      return;
    }
    if (request !== docsOpenRequest || reportAbort.signal.aborted) return;
    main.innerHTML = `<div class="docs__toolbar docs__toolbar--report">
        <button class="btn btn--sm docs__files-btn" id="docs-files">Files</button>
        <div class="docs__title">${esc(filename)}</div>
        <span class="docs__kind docs__kind--html">HTML</span>
        <time class="docs__date" datetime="${esc(n?.created || '')}">${esc(docsCreatedDate(n))}</time>
      </div>
      <div class="docs__report" id="docs-report"></div>`;
    const report = document.createElement('iframe');
    report.className = 'docs__report-frame';
    report.setAttribute('sandbox', 'allow-scripts');
    report.setAttribute('referrerpolicy', 'no-referrer');
    report.title = `${filename} · HTML`;
    docsReportFrame = report;
    report.srcdoc = source;
    $('#docs-report')?.appendChild(report);
    setDocsBrowse(keepBrowse);
    $('#docs-files')?.addEventListener('click', () => setDocsBrowse(true));
    return;
  }

  docsReportFrame = null;
  const canDelete = sel.kind === 'doc';
  main.innerHTML = `<div class="docs__toolbar">
      <button class="btn btn--sm docs__files-btn" id="docs-files">Files</button>
      <div class="docs__title">${esc(filename)}</div>
      <span class="docs__kind docs__kind--md">MD</span>
      <time class="docs__date" datetime="${esc(n?.created || '')}">${esc(docsCreatedDate(n))}</time>
      <button class="btn btn--sm" id="docs-mode">${docsMode === 'compose' ? 'Source' : 'Compose'}</button>
      <button class="btn btn--sm btn--red" id="docs-save" ${docsDirty ? '' : 'disabled'}>Save</button>
      ${canDelete ? '<button class="btn btn--sm btn--danger" id="docs-del">Delete</button>' : ''}
    </div>
    <textarea class="docs__edit" id="docs-body" spellcheck="true" ${docsMode === 'compose' ? 'hidden' : ''}></textarea>
    <div class="docs__compose prose" id="docs-compose" ${docsMode === 'source' ? 'hidden' : ''}></div>`;
  setDocsBrowse(keepBrowse);

  const body = $('#docs-body');
  body.value = n.body;
  const save = $('#docs-save');
  const mark = () => {
    docsDirty = true;
    save.disabled = false;
    docsDraft = { key: docsKey(sel), body: body.value, base: n.revision };
  };

  const renderCompose = () => {
    const compose = $('#docs-compose');
    if (!compose) return;
    const blocks = splitBlocks(body.value);
    compose.innerHTML = '';
    blocks.forEach((block, idx) => {
      const node = el(`<div class="docs__block" data-i="${idx}">${renderMarkdown(block) || '<p class="md__p md__empty">∅</p>'}</div>`);
      node.addEventListener('click', () => editBlock(idx));
      compose.appendChild(node);
    });
    if (!blocks.length || (blocks.length === 1 && !blocks[0].trim())) {
      compose.innerHTML = '';
      const empty = el(`<div class="docs__block docs__block--empty">Click to start writing…</div>`);
      empty.addEventListener('click', () => {
        docsDraft = { key: docsKey(sel), body: body.value, base: n.revision };
        docsMode = 'source';
        openDocsFile(docsSel, { keepDraft: true });
      });
      compose.appendChild(empty);
    }
  };

  const editBlock = (idx) => {
    const compose = $('#docs-compose');
    const blocks = splitBlocks(body.value);
    const cur = blocks[idx] ?? '';
    const ta = el(`<textarea class="docs__block-edit" spellcheck="true"></textarea>`);
    ta.value = cur;
    const target = compose.querySelector(`[data-i="${idx}"]`);
    if (!target) return;
    target.replaceWith(ta);
    ta.focus();
    ta.style.height = Math.max(48, ta.scrollHeight) + 'px';
    ta.addEventListener('input', () => { ta.style.height = 'auto'; ta.style.height = ta.scrollHeight + 'px'; mark(); });
    const commit = () => {
      blocks[idx] = ta.value;
      body.value = blocks.join('\n\n');
      mark();
      renderCompose();
    };
    ta.addEventListener('blur', commit);
    ta.addEventListener('keydown', (ev) => {
      if (ev.key === 'Escape') { ev.preventDefault(); ta.blur(); }
    });
  };

  body.addEventListener('input', mark);
  if (docsMode === 'compose') renderCompose();

  $('#docs-files').addEventListener('click', () => setDocsBrowse(true));
  $('#docs-mode').addEventListener('click', () => {
    docsDraft = { key: docsKey(sel), body: body.value, base: n.revision };
    docsMode = docsMode === 'compose' ? 'source' : 'compose';
    openDocsFile(docsSel, { keepDraft: true });
  });

  // expectRev: the revision this copy was loaded from. If the file changed on
  // disk since (another tab or device, an editor, git), the server refuses the
  // save instead of writing this stale copy over the newer file.
  const doSave = async () => {
    const saved = sel.kind === 'scratch'
      ? await docsPost('update', { scratch: true, title: n.title, body: body.value, expectRev: n.revision })
      : await docsPost('update', { path: sel.path, body: body.value, expectRev: n.revision });
    n.revision = saved?.revision;
    docsDirty = false;
    docsDraft = null;
    save.disabled = true;
    toast('Saved');
    await loadDocsIndex();
  };
  save.addEventListener('click', doSave);
  body.addEventListener('keydown', (ev) => {
    if ((ev.metaKey || ev.ctrlKey) && ev.key.toLowerCase() === 's') { ev.preventDefault(); doSave(); }
  });

  $('#docs-del')?.addEventListener('click', async () => {
    if (!confirm(`Delete ${filename} from the project?`)) return;
    await docsPost('delete', { path: sel.path });
    docsSel = { kind: 'scratch' };
    docsDraft = null;
    await loadDocsIndex();
    viewDocs();
    toast('Deleted');
  });
}

// A clean (unsaved-edit-free) open file reloads when the tab comes back, so a
// copy left open for hours never shows text that was since removed elsewhere.
function refreshDocsOnReturn() {
  if (document.hidden || VIEW !== 'docs' || docsDirty || !docsSel || docsReportFrame) return;
  openDocsFile(docsSel, { keepBrowse: docsBrowse });
}
window.addEventListener('focus', refreshDocsOnReturn);
document.addEventListener('visibilitychange', refreshDocsOnReturn);

// ---- AGENTS.md: the repository-root agent contract -----------------------------
let guidanceCache = null;
let guidanceRequest = null;
let guidanceEditing = false;
let guidanceDraft = null;
let guidanceBaseRevision = null;
let guidanceSaving = false;
let guidanceError = '';

function loadGuidance() {
  if (!guidanceRequest) {
    guidanceRequest = (async () => {
      const r = await fetch('/api/guidance');
      const j = await r.json().catch(() => ({}));
      if (!r.ok) throw new Error(j.message || 'AGENTS.md could not be loaded');
      if (j.path !== 'AGENTS.md' || typeof j.body !== 'string' || typeof j.revision !== 'string')
        throw new Error('The server does not expose the root AGENTS.md editor. Restart Tower.');
      guidanceCache = j;
    })().finally(() => { guidanceRequest = null; });
  }
  return guidanceRequest;
}

async function viewGuidance() {
  const v = $('#view');
  if (!guidanceCache) {
    v.innerHTML = '<div class="viewhead"><h1 class="h1">AGENTS.md</h1><span class="viewhead__sub">Loading…</span></div>';
    try { await loadGuidance(); }
    catch (e) {
      if (VIEW !== 'guidance') return;
      v.innerHTML = `<div class="empty"><div>AGENTS.md Load Failed: ${esc(e.message)}</div><button class="btn" id="guidance-retry">Retry</button></div>`;
      $('#guidance-retry').addEventListener('click', viewGuidance);
      return;
    }
  }
  if (VIEW !== 'guidance') return;

  const previous = $('#guidance-body');
  const selection = previous === document.activeElement
    ? { start: previous.selectionStart, end: previous.selectionEnd, direction: previous.selectionDirection, scroll: previous.scrollTop }
    : null;
  const body = guidanceDraft ?? guidanceCache.body;
  const updated = String(guidanceCache.updated || '').slice(0, 19).replace('T', ' ');
  v.innerHTML = `<div class="viewhead"><h1 class="h1">AGENTS.md</h1>
      <span class="viewhead__sub">Repository-Root Instructions for Every Agent</span>
    </div>
    <section class="guidance">
      <div class="guidance__seal">
        <span>Owner Controlled</span>
        <b>Agents may read this file. Changes require the owner's explicit permission.</b>
      </div>
      <div class="guidance__toolbar">
        <span class="docs__meta">${esc(guidanceCache.path)} · ${esc(updated)}</span>
        ${guidanceEditing
          ? `<button class="btn btn--ghost" id="guidance-cancel" ${guidanceSaving ? 'disabled' : ''}>Cancel</button><button class="btn btn--red" id="guidance-save" ${guidanceSaving ? 'disabled' : ''}>${guidanceSaving ? 'Saving…' : 'Save'}</button>`
          : '<button class="btn" id="guidance-edit">Edit AGENTS.md</button>'}
      </div>
      ${guidanceError ? `<p class="guidance__error" role="alert">${esc(guidanceError)}</p>` : ''}
      <textarea class="docs__edit guidance__edit" id="guidance-body" aria-label="AGENTS.md source" spellcheck="true" ${guidanceEditing ? '' : 'hidden'}></textarea>
      <div class="guidance__read prose" id="guidance-read" ${guidanceEditing ? 'hidden' : ''}></div>
    </section>`;

  const textarea = $('#guidance-body');
  textarea.value = body;
  $('#guidance-read').innerHTML = splitBlocks(body).map(renderMarkdown).join('');
  if (guidanceEditing) {
    textarea.focus({ preventScroll: true });
    if (selection) {
      textarea.setSelectionRange(selection.start, selection.end, selection.direction);
      textarea.scrollTop = selection.scroll;
    }
  }

  $('#guidance-edit')?.addEventListener('click', async ev => {
    ev.currentTarget.disabled = true;
    try {
      await loadGuidance();
      if (VIEW !== 'guidance' || guidanceEditing) return;
      guidanceEditing = true;
      guidanceDraft = guidanceCache.body;
      guidanceBaseRevision = guidanceCache.revision;
      guidanceError = '';
    } catch (e) { toast(e.message, true); }
    if (VIEW === 'guidance') viewGuidance();
  });

  const cancel = async () => {
    if (guidanceSaving) return;
    guidanceEditing = false;
    guidanceDraft = null;
    guidanceBaseRevision = null;
    guidanceError = '';
    guidanceCache = null;
    await viewGuidance();
    if (VIEW === 'guidance') $('#guidance-edit')?.focus();
  };
  $('#guidance-cancel')?.addEventListener('click', cancel);
  textarea.addEventListener('input', () => { guidanceDraft = textarea.value; });

  const save = async () => {
    if (!guidanceEditing || guidanceSaving) return;
    const submitted = textarea.value;
    guidanceDraft = submitted;
    guidanceSaving = true;
    guidanceError = '';
    $('#guidance-save').disabled = true;
    $('#guidance-save').textContent = 'Saving…';
    $('#guidance-cancel').disabled = true;
    try {
      const r = await fetch('/api/guidance/update', {
        method: 'POST',
        headers: { 'content-type': 'application/json' },
        body: JSON.stringify({ body: submitted, expectRev: guidanceBaseRevision }),
      });
      const j = await r.json().catch(() => ({}));
      if (!r.ok || j.ok === false) {
        guidanceError = j.error === 'E_CONFLICT'
          ? 'AGENTS.md changed. Your draft is kept. Copy your edits before canceling to load the latest file.'
          : `${j.message || 'Save failed'}. Your draft is kept.`;
        return;
      }
      guidanceCache = j.result;
      guidanceBaseRevision = j.result.revision;
      if (guidanceDraft === submitted) {
        guidanceDraft = null;
        guidanceEditing = false;
      }
      toast(guidanceEditing ? 'Saved. Your newer edits are still unsaved.' : 'AGENTS.md saved');
    } catch {
      guidanceError = 'Server unreachable. Your draft is kept. Retry when the connection returns.';
    } finally {
      guidanceSaving = false;
      if (VIEW === 'guidance') {
        await viewGuidance();
        if (!guidanceEditing) $('#guidance-edit')?.focus();
      }
    }
  };
  $('#guidance-save')?.addEventListener('click', save);
  textarea.addEventListener('keydown', ev => {
    if ((ev.metaKey || ev.ctrlKey) && ev.key.toLowerCase() === 's') {
      ev.preventDefault();
      ev.stopPropagation();
      save();
    } else if (ev.key === 'Escape') {
      ev.preventDefault();
      ev.stopPropagation();
      cancel();
    }
  });
}
// ---- Gauntlet tab: the gauntlet table (#6834) ------------------------------
// The server serves the table over the grid planned from the entries'
// manifests (App/gauntlet-standings.mjs). The table fills in as the harness
// measures, so the tab refetches it each time it draws and every 20 s while
// it is open. A grid cell opens its detail panel; the open one stays open
// across a refresh.
let gauntletCache = null;
let gauntletOpen = null;
let gauntletTimer = null;
// Which Jet the page judges: 'build' (Compiled) or 'run' (Scripting).
let gauntletMode = 'build';

async function loadGauntlet() {
  const r = await fetch('/api/gauntlet/standings');
  const j = await r.json().catch(() => ({}));
  gauntletCache = r.ok ? { data: j, error: null } : { data: null, error: j.message || 'Gauntlet standings fetch failed' };
}

function showGauntletDetail(v, view, entry, peer, mode = 'build') {
  const panel = v.querySelector('[data-gdetail]');
  if (!panel) return;
  v.querySelectorAll('.gcell--selected').forEach((cell) => cell.classList.remove('gcell--selected'));
  const detail = entry ? gauntletDetail(view, entry, peer, mode) : null;
  gauntletOpen = detail ? { entry, peer, mode } : null;
  panel.hidden = !detail;
  panel.innerHTML = renderGauntletDetail(detail);
  if (!detail) return;
  const selector = `[data-gentry="${CSS.escape(entry)}"][data-gmode="${CSS.escape(mode)}"][data-gpeer="${CSS.escape(peer)}"]`;
  v.querySelector(selector)?.classList.add('gcell--selected');
}

async function viewGauntlet() {
  const v = $('#view');
  if (!gauntletCache) v.innerHTML = '<div class="viewhead"><h1 class="h1">Gauntlet</h1><span class="viewhead__sub">Loading…</span></div>';
  try { await loadGauntlet(); }
  catch (e) {
    if (!gauntletCache) {
      v.innerHTML = `<div class="empty"><div>Gauntlet Load Failed: ${esc(e.message)}</div></div>`;
      return;
    }
  }
  const view = gauntletCache.data ? projectGauntletStandings(gauntletCache.data) : null;
  const body = view ? renderGauntletStandings(view, gauntletMode)
    : `<div class="empty">Gauntlet Unavailable: ${esc(gauntletCache.error || 'No Standings Data')}</div>`;
  v.innerHTML = `<div class="viewhead viewhead--gauntlet"><h1 class="h1">Gauntlet</h1>
      <span class="viewhead__sub">Compile Time, Startup, Run Time &amp; Memory vs. Peers · Click Any Cell for Details</span>
    </div>${body}`;
  if (!view) return;
  const open = (event) => {
    if (event.target.closest('[data-gclose]')) return showGauntletDetail(v, view, null, null);
    const toggle = event.target.closest('[data-gview]');
    if (toggle && event.type === 'click') {
      if (toggle.dataset.gview === gauntletMode) return;
      gauntletMode = toggle.dataset.gview;
      gauntletOpen = null;
      return viewGauntlet();
    }
    const cell = event.target.closest('[data-gpeer]');
    if (!cell) return;
    if (event.type === 'keydown') {
      if (event.key !== 'Enter' && event.key !== ' ') return;
      event.preventDefault();
    }
    const mode = cell.dataset.gmode || 'build';
    const same = gauntletOpen && gauntletOpen.entry === cell.dataset.gentry && gauntletOpen.peer === cell.dataset.gpeer && gauntletOpen.mode === mode;
    showGauntletDetail(v, view, same ? null : cell.dataset.gentry, cell.dataset.gpeer, mode);
    if (!same) v.querySelector('[data-gdetail]')?.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  };
  v.querySelector('.standings')?.addEventListener('click', open);
  v.querySelector('.standings')?.addEventListener('keydown', open);
  if (gauntletOpen) showGauntletDetail(v, view, gauntletOpen.entry, gauntletOpen.peer, gauntletOpen.mode);
  clearTimeout(gauntletTimer);
  gauntletTimer = setTimeout(() => {
    if ($('#view').querySelector('.viewhead--gauntlet')) viewGauntlet();
  }, 20_000);
}

// ---- why / history -------------------------------------------------------------
// The decision history (App/why.mjs over /api/why/*): search every ballot,
// verdict and recorded ruling; each hit shows the ruling in force first, and
// opens into its timeline (Original → Revisions → Current) with the options
// that were turned down and why.
const WHY_STATUS_LABEL = { current: 'Current', superseded: 'Superseded', rejected: 'Rejected', open: 'Open' };
const whyState = { q: '', topic: '', status: 'all', topics: null, result: null, error: null, items: {} };
const WHY_ACRONYMS = new Set(['ffi', 'ir', 'cli', 'db']);
const whyTitle = (topic) => String(topic || '').split('-').filter(Boolean)
  .map(w => WHY_ACRONYMS.has(w) ? w.toUpperCase() : w[0].toUpperCase() + w.slice(1)).join(' / ');
const whyPill = (status) => `<span class="why-pill why-pill--${esc(status)}">${esc(WHY_STATUS_LABEL[status] || status)}</span>`;

async function whyFetch(path) {
  const r = await fetch(path);
  const j = await r.json().catch(() => ({}));
  if (!r.ok) throw new Error(j.message || `${path} failed`);
  return j;
}

function whyRejected(list) {
  if (!list?.length) return '';
  return `<div class="why-rejected"><div class="why-label">Discarded Alternatives</div><ul>${list.map(r =>
    `<li><b>${esc(r.option)}</b>${r.why_not ? ` — ${esc(r.why_not)}` : ''}</li>`).join('')}</ul></div>`;
}

function whyStep(rec, label) {
  const sources = (rec.sources || []).slice(0, 12);
  return `<li class="why-step why-step--${esc(rec.status)}">
    <div class="why-step__head"><span class="why-label">${esc(label)}</span>
      <span class="num">${esc(rec.id)}</span>${whyPill(rec.status)}<span class="num">${esc(rec.date || '')}</span></div>
    <div class="why-step__title">${esc(rec.title)}</div>
    ${rec.ruling ? `<p class="why-ruling">${esc(rec.ruling)}</p>` : ''}
    ${rec.why ? `<p class="why-why"><span class="why-label">Why</span> ${esc(rec.why)}</p>` : ''}
    ${whyRejected(rec.rejected)}
    ${sources.length ? `<div class="why-sources"><span class="why-label">Sources</span> ${sources.map(s => `<code>${esc(s)}</code>`).join(' ')}</div>` : ''}
  </li>`;
}

// Oldest first: the original ruling, each revision, then the one in force.
function whyTimeline(item) {
  const steps = [...item.history].reverse();
  const rows = steps.map((rec, i) => whyStep(rec, i === 0 ? 'Original' : 'Revision'));
  rows.push(whyStep(item.current, steps.length ? 'Current' : 'Ruling'));
  return `<ol class="why-timeline">${rows.join('')}</ol>`;
}

function whyItem(rec) {
  const replaced = rec.replaced ? `<span class="why-meta">Replaced ${rec.replaced} Earlier Ruling${rec.replaced === 1 ? '' : 's'}</span>` : '';
  const matched = rec.matched?.length
    ? `<div class="why-meta">Matched: ${rec.matched.map(m => `${esc(m.id)} (${esc(WHY_STATUS_LABEL[m.status] || m.status)})`).join(', ')}</div>` : '';
  return `<article class="why-item why-item--${esc(rec.status)}">
    <header class="why-item__head"><span class="num">${esc(rec.id)}</span>${whyPill(rec.status)}
      <span class="why-topic">${esc(whyTitle(rec.topic))}</span><span class="num">${esc(rec.date || '')}</span>${replaced}</header>
    <h2 class="why-item__title">${esc(rec.title)}</h2>
    ${rec.ruling ? `<div class="why-current"><div class="why-label">${rec.status === 'current' ? 'Current Ruling' : 'Ruling'}</div><p>${esc(rec.ruling)}</p></div>` : ''}
    ${rec.why ? `<p class="why-why"><span class="why-label">Why</span> ${esc(rec.why)}</p>` : ''}
    ${matched}
    <details class="why-more" data-why-id="${esc(rec.id)}"><summary>Timeline${rec.rejectedCount ? ` &amp; ${rec.rejectedCount} Discarded Alternative${rec.rejectedCount === 1 ? '' : 's'}` : ''}</summary>
      <div class="why-more__body">${whyState.items[rec.id] ? whyTimeline(whyState.items[rec.id]) : '<span class="viewhead__sub">Loading…</span>'}</div></details>
  </article>`;
}

function whyBody() {
  if (whyState.error) return `<div class="empty"><div>Why / History Unavailable: ${esc(whyState.error)}</div></div>`;
  const res = whyState.result;
  if (!res) return `<div class="empty"><div class="empty__glyph">?</div><div>Search Every Ballot, Verdict &amp; Recorded Ruling — or Pick a Topic</div></div>`;
  if (!res.results.length) return `<div class="empty"><div>No Rulings Match</div></div>`;
  return `<div class="viewhead__sub why-count">${res.total} Ruling Chain${res.total === 1 ? '' : 's'} · Showing ${res.results.length} · Rulings in Force First</div>
    <div class="why-list">${res.results.map(whyItem).join('')}</div>`;
}

async function whySearch() {
  const { q, topic, status } = whyState;
  if (!q.trim() && !topic && status === 'all') { whyState.result = null; return; }
  const params = new URLSearchParams({ q, status, limit: '25' });
  whyState.items = {};
  if (topic) params.set('topic', topic);
  try { whyState.result = await whyFetch(`/api/why/search?${params}`); whyState.error = null; }
  catch (e) { whyState.error = e.message; }
}

async function viewWhy() {
  const v = $('#view');
  if (!whyState.topics) {
    try { whyState.topics = (await whyFetch('/api/why/topics')).topics; }
    catch (e) { whyState.error = e.message; whyState.topics = []; }
  }
  const topicOptions = whyState.topics.map(t =>
    `<option value="${esc(t.topic)}"${t.topic === whyState.topic ? ' selected' : ''}>${esc(whyTitle(t.topic))} (${t.total})</option>`).join('');
  const statusOptions = ['all', 'current', 'superseded', 'rejected', 'open'].map(s =>
    `<option value="${s}"${s === whyState.status ? ' selected' : ''}>${s === 'all' ? 'All Statuses' : WHY_STATUS_LABEL[s]}</option>`).join('');
  v.innerHTML = `<div class="viewhead viewhead--why"><h1 class="h1">Why / History</h1>
      <span class="viewhead__sub">What Was Decided, Why &amp; What It Replaced</span></div>
    <form class="why-bar" data-why-form>
      <input type="search" name="q" class="why-bar__q" placeholder="Search Decisions — e.g. String Builder, #Defer" value="${esc(whyState.q)}" autocomplete="off">
      <select name="topic" aria-label="Topic"><option value="">All Topics</option>${topicOptions}</select>
      <select name="status" aria-label="Status">${statusOptions}</select>
      <button class="btn" type="submit">Search</button>
    </form>
    <div data-why-body>${whyBody()}</div>`;
  const form = v.querySelector('[data-why-form]');
  const redraw = () => { v.querySelector('[data-why-body]').innerHTML = whyBody(); };
  const submit = async (event) => {
    event?.preventDefault();
    whyState.q = form.q.value;
    whyState.topic = form.topic.value;
    whyState.status = form.status.value;
    await whySearch();
    if (VIEW === 'why') redraw();
  };
  form.addEventListener('submit', submit);
  form.topic.addEventListener('change', submit);
  form.status.addEventListener('change', submit);
  v.querySelector('[data-why-body]').addEventListener('toggle', async (event) => {
    const details = event.target.closest?.('[data-why-id]');
    if (!details?.open) return;
    const id = details.dataset.whyId;
    const body = details.querySelector('.why-more__body');
    try { whyState.items[id] ||= await whyFetch(`/api/why/item/${encodeURIComponent(id)}`); body.innerHTML = whyTimeline(whyState.items[id]); }
    catch (e) { body.innerHTML = `<span class="viewhead__sub">Timeline Load Failed: ${esc(e.message)}</span>`; }
  }, true);
  if (!whyState.result && !whyState.error && (whyState.q || whyState.topic || whyState.status !== 'all')) await submit();
}

const RENDER = { now: viewNow, board: viewBoard, closest: viewClosest, guidance: viewGuidance, gauntlet: viewGauntlet, docs: viewDocs, why: viewWhy };
function renderView() {
  try { (RENDER[VIEW] || viewNow)(); }
  catch (err) {
    console.error(err);
    $('#view').appendChild(el(`<div class="empty"><div class="empty__glyph">✕</div><div>Render error: ${esc(err?.message || err)}</div></div>`));
  }
}
function render() {
  if (!S) return;
  renderBeacon();
  renderChrome();
  renderView();
}
function go(view) { VIEW = view; location.hash = view; render(); }

document.addEventListener('keydown', (e) => {
  if (focusIds) {
    if (e.key === 'Escape') { e.preventDefault(); return exitFocus(); }
    if (/INPUT|TEXTAREA/.test(document.activeElement?.tagName)) return;
    const d = S.decisions.find(x => x.id === focusIds[focusIdx]);
    if (e.key === 'ArrowLeft') return focusGo(-1);
    if (e.key === 'ArrowRight') return focusGo(1);
    if (e.key === 'Enter') { if (focusIds.some(id => pick[id])) recordBatch(); else focusGo(1); return; }
    const n = parseInt(e.key, 10);
    const options = d ? displayedOptions(d) : [];
    if (n >= 1 && n <= 9 && options[n - 1]) { pick[d.id] = options[n - 1].key; updateChoice(); }
    return;
  }
  if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); return openPalette(); }
  if (paletteOpen) return;   // palette handles its own keys
  if (e.key === 'Escape') return closeDetail();
  if (openCard || /input|textarea|select/i.test(document.activeElement?.tagName) || document.activeElement?.isContentEditable) return;
  if (VIEW === 'now') {
    if (e.key === 'j' || e.key === 'ArrowDown') { e.preventDefault(); return nowMove(1); }
    if (e.key === 'k' || e.key === 'ArrowUp') { e.preventDefault(); return nowMove(-1); }
    if (e.key === 'Enter' && nowSel >= 0) { e.preventDefault(); return nowActivate(); }
  }
  const i = ['1', '2', '3', '4'].indexOf(e.key);
  if (i >= 0 && VIEWS[i]) go(VIEWS[i].id);
});

// ---- command palette (⌘K / Ctrl-K) -------------------------------------------
let paletteOpen = false;
function paletteItems(q) {
  const needle = q.toLowerCase();
  const hit = (s) => s.toLowerCase().includes(needle);
  const items = [];
  for (const v of VIEWS) if (!q || hit(v.name)) items.push({ label: `view · ${v.name}`, act: () => go(v.id) });
  for (const d of openGenericDecisions()) if (!q || hit(d.id + ' ' + d.title)) items.push({ label: `decide · ${d.id} — ${d.title.slice(0, 60)}`, act: () => focusAll(d.id) });
  for (const c of allCards()) {
    if (c.phase === 'done' && q.length < 2) continue;
    if (!q || hit('#' + c.num + ' ' + c.title)) items.push({ label: `card · #${c.num} ${c.title.slice(0, 60)} (${phaseLabel(c.phase)})`, act: () => showDetail(c.id) });
  }
  return items.slice(0, 12);
}
function openPalette() {
  if (paletteOpen) return;
  paletteOpen = true;
  let sel = 0;
  const box = el(`<div class="palette" role="dialog" aria-label="Jump to">
      <input class="palette__in" placeholder="Jump to card, ballot, agent, view…" aria-label="Search">
      <div class="palette__list"></div></div>`);
  const scrim = el('<div class="scrim"></div>');
  document.body.append(scrim, box);
  const input = $('.palette__in', box);
  const list = $('.palette__list', box);
  let items = [];
  const paint = () => {
    items = paletteItems(input.value.trim());
    sel = Math.min(sel, Math.max(0, items.length - 1));
    list.innerHTML = items.map((it, i) => `<button class="palette__item ${i === sel ? 'sel' : ''}">${esc(it.label)}</button>`).join('') || '<div class="palette__empty">no matches</div>';
    list.querySelectorAll('.palette__item').forEach((n, i) => n.addEventListener('click', () => pick(i)));
  };
  const close = () => { paletteOpen = false; box.remove(); scrim.remove(); };
  const pick = (i) => { const it = items[i]; close(); it?.act(); };
  input.addEventListener('input', () => { sel = 0; paint(); });
  input.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') { e.preventDefault(); close(); }
    else if (e.key === 'ArrowDown') { e.preventDefault(); sel = Math.min(items.length - 1, sel + 1); paint(); }
    else if (e.key === 'ArrowUp') { e.preventDefault(); sel = Math.max(0, sel - 1); paint(); }
    else if (e.key === 'Enter') { e.preventDefault(); pick(sel); }
  });
  scrim.addEventListener('click', close);
  paint(); input.focus();
}
$('#scrim').addEventListener('click', closeDetail);
window.addEventListener('hashchange', () => {
  let h = location.hash.slice(1);
  if (h === 'scratch') h = 'docs';
  if (RENDER[h]) { VIEW = h; render(); }
});

checkVersion();
document.addEventListener('visibilitychange', () => { if (!document.hidden) { refresh(); checkVersion(); } });

// Card references anywhere (`#N`, `#N cM`) open that card. Inside an editable
// field a link press must not focus the field, which swaps in its raw source.
document.addEventListener('click', (e) => {
  const ref = e.target instanceof Element ? e.target.closest('[data-card-num]') : null;
  if (!ref) return;
  e.preventDefault();
  showCardNum(Number(ref.dataset.cardNum), ref.dataset.crit ? Number(ref.dataset.crit) : null);
});
document.addEventListener('mousedown', (e) => {
  if (e.target instanceof Element && e.target.closest('[contenteditable] :is([data-card-num], a[href])')) e.preventDefault();
});

// PWA: service worker (offline shell only — web push removed)
if ('serviceWorker' in navigator) navigator.serviceWorker.register('/sw.js').catch(() => {});

{
  let h = location.hash.slice(1);
  if (h === 'scratch') h = 'docs';
  if (RENDER[h]) VIEW = h;
}
// top-level await: the window load event waits for the first full render
await refresh();
try {
  const y = Number(sessionStorage.getItem('tower.scroll'));
  sessionStorage.removeItem('tower.scroll');
  if (y) window.scrollTo(0, y);
} catch { /* private mode */ }
// Live updates resume from the revision just rendered: the stream sends only
// deltas from here (fallback: slow poll).
connectStream();
// "Updated 5 min ago" labels stay true without a redraw.
setInterval(() => refreshRelativeTimes(document), 60_000);
// Docs tab count needs the index before the owner opens Docs
loadDocsIndex().then(() => { if (S) renderChrome(); }).catch(() => {});
// deep links: ?focus=<decisionId> opens focus mode, ?open=<cardId|#n> a card
const qs = new URLSearchParams(location.search);
if (qs.get('focus') && S) focusAll(qs.get('focus'));
if (qs.get('open') && S) showDetail(qs.get('open'));
if (qs.get('legend')) openLegend();
