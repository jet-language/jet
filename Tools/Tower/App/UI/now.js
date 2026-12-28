// Now notifications; navigation and collapse persistence stay in tower.js.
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
  const open = isOpen('notifications', true);
  return `<details class="report report--notifications${count ? ' report--notifications-unread' : ''}" data-report="notifications"${open ? ' open' : ''}>
    <summary class="report__summary">
      <span class="report__chev" aria-hidden="true">▸</span>
      <span class="report__label">Notifications</span>
      <span class="report__summary-title">${title}</span>
      ${meta ? `<span class="report__summary-meta">${meta}</span>` : ''}
    </summary>
    <div class="report__content">${body}</div>
  </details>`;
}
