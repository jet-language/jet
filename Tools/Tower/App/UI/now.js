// Pure Now report rendering; navigation and collapse persistence stay in
// tower.js. Each report is a <details data-report="key"> section whose
// one-line summary (title + when it was updated) stays visible when folded.
import { renderMarkdown } from './markdown.js';

const esc = value => String(value ?? '').replace(/[&<>"]/g,
  char => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[char]);

const MINUTE = 60_000;
// "just now" / "12 min ago" / "5 h ago" for the last two days, then the date.
export function relativeTime(value, now = Date.now()) {
  const at = Date.parse(value);
  if (!Number.isFinite(at)) return String(value ?? '');
  const minutes = Math.round(Math.max(0, now - at) / MINUTE);
  if (minutes < 1) return 'just now';
  if (minutes < 60) return `${minutes} min ago`;
  const hours = Math.round(minutes / 60);
  if (hours < 48) return `${hours} h ago`;
  return new Date(at).toLocaleDateString(undefined, { year: 'numeric', month: 'short', day: 'numeric' });
}
const stamp = value => `<time datetime="${esc(value)}" title="${esc(new Date(value).toLocaleString())}" data-rel>${esc(relativeTime(value))}</time>`;

// Keep "N min ago" labels honest between redraws.
export function refreshRelativeTimes(root, now = Date.now()) {
  for (const node of root.querySelectorAll('time[data-rel]')) {
    const text = relativeTime(node.getAttribute('datetime'), now);
    if (node.textContent !== text) node.textContent = text;
  }
}

const links = (items = []) => items.length ? `<div class="report__links">${items.map(link =>
  `<button class="btn btn--ghost btn--sm" ${link.decision ? `data-report-decision="${esc(link.decision)}"` : ''} ${link.card || link.cardId ? `data-report-card="${esc(link.card || link.cardId)}"` : ''}>${esc(link.label || link.card || link.decision)} →</button>`
).join('')}</div>` : '';

// Sections open by default; nested history folds by default.
export const REPORT_DEFAULTS = Object.freeze({ notifications: true, briefing: true, status: true, 'briefing-history': false });
const defaultOpen = key => REPORT_DEFAULTS[key] ?? false;

function section({ key, cls = '', label, title = '', meta = '', body, isOpen }) {
  const open = isOpen(key, defaultOpen(key));
  return `<details class="report ${cls}" data-report="${esc(key)}"${open ? ' open' : ''}>
    <summary class="report__summary"><span class="report__chev" aria-hidden="true">▸</span><span class="report__label">${label}</span>${title ? `<span class="report__summary-title">${title}</span>` : ''}${meta ? `<span class="report__summary-meta">${meta}</span>` : ''}</summary>
    <div class="report__content">${body}</div>
  </details>`;
}

const NOTIF_KIND_LABEL = Object.freeze({ ready: 'Ready', alert: 'Alert', info: 'Update' });

export function renderNotifications(notifications = [], { isOpen = (_key, fallback) => fallback } = {}) {
  const items = Array.isArray(notifications) ? notifications : [];
  const count = items.length;
  const latest = items[0];
  const title = count
    ? `<span class="notif__count">${count} unread</span> ${esc(latest.title)}`
    : 'All caught up';
  const meta = latest ? `${stamp(latest.created)} · ${esc(latest.by)}` : '';
  const body = count
    ? `<div class="notif__bar"><span class="report__meta">${count} unread notification${count === 1 ? '' : 's'}</span><button class="btn btn--ghost btn--sm" data-notif-clear-all>Clear all</button></div>
      <div class="notif__list">${items.map(item => {
        const kind = NOTIF_KIND_LABEL[item.kind] ? item.kind : 'info';
        return `<article class="notif notif--${esc(kind)}" data-notif-id="${esc(item.id)}">
          <div class="notif__head">
            <span class="notif__kind notif__kind--${esc(kind)}">${esc(NOTIF_KIND_LABEL[kind])}</span>
            <strong class="notif__title">${esc(item.title)}</strong>
            <span class="notif__meta">${stamp(item.created)} · ${esc(item.by)}</span>
            <button class="btn btn--ghost btn--sm notif__clear" data-notif-clear="${esc(item.id)}" aria-label="Clear notification">Clear</button>
          </div>
          ${item.body ? `<div class="notif__body">${renderMarkdown(item.body)}</div>` : ''}
          ${links(item.links)}
        </article>`;
      }).join('')}</div>`
    : '<p class="report__empty">All caught up — no unread notifications.</p>';
  return section({
    key: 'notifications',
    cls: count ? 'report--notifications report--notifications-unread' : 'report--notifications',
    label: 'Notifications',
    title,
    meta,
    body,
    isOpen,
  });
}

export const briefingBody = record => `<div class="report__body">${renderMarkdown(record.body)}${(record.sections || []).map(part =>
  `<section><h3>${esc(part.title)}</h3>${renderMarkdown(part.body)}${links(part.links)}</section>`
).join('')}</div>`;

// isOpen(key, fallback) supplies the owner's saved open/closed choice. A
// folded past briefing carries only its summary and data-report key; the caller
// fills the body with briefingBody when the owner opens it, so a long history
// costs nothing on every live redraw.
export function renderNowReports({ briefings = [], statusSnapshot = null } = {}, { isOpen = (_key, fallback) => fallback } = {}) {
  const [latest, ...history] = briefings;
  const historyKey = 'briefing-history';
  const historyOpen = isOpen(historyKey, defaultOpen(historyKey));
  const past = history.length ? `<details class="report__history" data-report="${historyKey}"${historyOpen ? ' open' : ''}><summary>Briefing History · ${history.length}</summary>${history.map(record => {
    const key = `briefing:${record.id}`;
    const open = isOpen(key, false);
    return `<details class="report__past" data-report="${esc(key)}"${open ? ' open' : ''}><summary>${esc(record.title)} · ${stamp(record.created)} · ${esc(record.by)}</summary>${historyOpen && open ? briefingBody(record) : ''}</details>`;
  }).join('')}</details>` : '';
  const brief = section({
    key: 'briefing', cls: 'report--briefing', label: 'Latest Briefing', isOpen,
    title: latest ? esc(latest.title) : 'None Yet',
    meta: latest ? `${stamp(latest.created)} · ${esc(latest.by)}` : '',
    body: `${latest ? briefingBody(latest) : '<p class="report__empty">No briefing posted yet.</p>'}${past}`,
  });

  const s = statusSnapshot;
  const status = section({
    key: 'status', cls: 'report--status', label: 'Status Board', isOpen,
    title: s?.summary ? esc(s.summary.length > 110 ? `${s.summary.slice(0, 109)}…` : s.summary) : '',
    meta: s ? `Updated ${stamp(s.updatedAt || s.created)} · ${esc(s.by)}` : 'No Snapshot Yet',
    body: s ? `${s.summary ? `<p class="report__lead">${esc(s.summary)}</p>` : ''}
      <div class="report__label">Milestones</div><div class="report__grid">${s.milestones.map(m =>
        `<article class="report__tile"><div class="report__head"><h3>${esc(m.title)}</h3><span class="report__state">${esc(m.state)}</span></div>
        ${Object.entries(m.progress).map(([label, percent]) => `<div class="report__metric"><label>${esc(label)} <b>${esc(percent)}%</b><progress max="100" value="${esc(percent)}" aria-label="${esc(m.title)}: ${esc(label)}">${esc(percent)}%</progress></label></div>`).join('')}${links(m.links)}</article>`
      ).join('') || '<p class="report__empty">No milestones in this snapshot.</p>'}</div>
      <div class="report__label">Workstreams &amp; Lanes</div><div class="report__grid">${s.workstreams.map(w =>
        `<article class="report__tile"><div class="report__head"><h3>${esc(w.title)}</h3><span class="report__state">${esc(w.state)}</span></div>
        <div class="report__meta">Updated ${stamp(w.updatedAt || s.updatedAt || s.created)}</div>
        <p><b>Active Workers:</b> ${esc(w.workers.join(', ') || 'None')}</p>
        ${w.blockers.length ? `<ul class="report__blockers">${w.blockers.map(b => `<li>${esc(b)}</li>`).join('')}</ul>` : '<p class="report__empty">No reported blockers.</p>'}${links(w.links)}</article>`
      ).join('') || '<p class="report__empty">No workstreams in this snapshot.</p>'}</div>
      <div class="report__meta">Snapshot posted ${stamp(s.created)}. Reported progress; card gates and ballots remain authoritative.</div>`
      : '<p class="report__empty">No status snapshot posted yet.</p>',
  });

  return brief + status;
}
