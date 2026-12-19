/* Mini-Obsidian — application shell.
   Hand-written, no dependencies, works offline. */
(function () {
  'use strict';

  // ---------------------------------------------------------------- helpers

  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

  const esc = (s) => String(s == null ? '' : s)
    .replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;').replace(/'/g, '&#39;');

  function debounce(fn, ms) {
    let t = 0;
    const wrapped = (...a) => { clearTimeout(t); t = setTimeout(() => fn(...a), ms); };
    wrapped.cancel = () => clearTimeout(t);
    return wrapped;
  }

  async function api(path, opts) {
    const res = await fetch(path, opts);
    if (!res.ok) throw new Error(res.status + ' ' + res.statusText + ' — ' + path);
    const ct = res.headers.get('content-type') || '';
    return ct.includes('application/json') ? res.json() : res.text();
  }

  const jsonPost = (path, body, method = 'POST') => api(path, {
    method,
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(body),
  });

  function icon(id) { return '<svg aria-hidden="true"><use href="#i-' + id + '"/></svg>'; }

  function toast(message, kind) {
    const host = $('#toasts');
    const el = document.createElement('div');
    el.className = 'toast' + (kind === 'error' ? ' is-error' : kind === 'ok' ? ' is-ok' : '');
    el.textContent = message;
    host.appendChild(el);
    setTimeout(() => {
      el.classList.add('is-leaving');
      setTimeout(() => el.remove(), 200);
    }, 3200);
  }

  // ---------------------------------------------------------------- dialogs

  const DIALOG = { onDismiss: null };

  // One reusable modal for prompts, pickers and confirmations. Actions call
  // onClick; returning false keeps the dialog open (useful for validation).
  function openDialog(opts) {
    DIALOG.onDismiss = opts.onDismiss || null;
    $('#dialogTitle').textContent = opts.title || '';
    $('#dialogBody').innerHTML = opts.bodyHtml || '';
    const host = $('#dialogActions');
    host.innerHTML = '';
    (opts.actions || []).forEach((a) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = a.kind === 'primary' ? 'btn-primary' : a.kind === 'danger' ? 'btn-primary btn-danger' : 'btn-ghost';
      btn.textContent = a.label;
      btn.addEventListener('click', async () => {
        const keep = a.onClick ? await a.onClick() : undefined;
        if (keep !== false) closeDialog(false);
      });
      host.appendChild(btn);
    });
    $('#dialogOverlay').hidden = false;
    const focusEl = $('#dialogBody input, #dialogBody .dialog-choice, #dialogActions .btn-primary');
    if (focusEl) requestAnimationFrame(() => focusEl.focus());
    if (opts.onMount) opts.onMount();
  }

  function closeDialog(dismissed) {
    const overlay = $('#dialogOverlay');
    if (!overlay || overlay.hidden) return;
    overlay.hidden = true;
    const fn = DIALOG.onDismiss;
    DIALOG.onDismiss = null;
    if (dismissed && fn) fn();
  }

  function confirmDialog(opts) {
    return new Promise((resolve) => {
      let settled = false;
      const finish = (v) => { if (settled) return; settled = true; resolve(v); };
      openDialog({
        title: opts.title,
        bodyHtml: opts.bodyHtml,
        onDismiss: () => finish(false),
        actions: [
          { label: opts.cancelLabel || 'Cancel', kind: 'ghost', onClick: () => { finish(false); } },
          { label: opts.confirmLabel || 'Confirm', kind: opts.danger ? 'danger' : 'primary', onClick: () => { finish(true); } },
        ],
      });
    });
  }

  function pickLinkDialog() {
    return new Promise((resolve) => {
      let settled = false;
      const finish = (v) => { if (settled) return; settled = true; resolve(v); };
      const notes = (S.notes || []).slice(0, 60);
      openDialog({
        title: 'Insert link',
        bodyHtml: '<p>Pick another note to link to, or paste a web address.</p>' +
          '<input type="text" id="dialogLinkInput" placeholder="Search notes or paste https://..." autocomplete="off" spellcheck="false">' +
          '<div class="dialog-choices" id="dialogLinkList" style="max-height:220px;overflow-y:auto;margin-top:10px"></div>',
        onDismiss: () => finish(null),
        actions: [
          { label: 'Cancel', kind: 'ghost', onClick: () => { finish(null); } },
          {
            label: 'Insert link',
            kind: 'primary',
            onClick: () => {
              const raw = ($('#dialogLinkInput').value || '').trim();
              if (!raw) return false;
              const exact = notes.find((n) => n.title.toLowerCase() === raw.toLowerCase());
              finish(exact ? '[[' + exact.title + ']]' : raw);
            },
          },
        ],
        onMount() {
          const inp = $('#dialogLinkInput');
          const list = $('#dialogLinkList');
          const renderList = (q) => {
            const term = (q || '').trim().toLowerCase();
            const hits = notes.filter((n) => !term || n.title.toLowerCase().includes(term)).slice(0, 20);
            if (!hits.length) {
              list.innerHTML = '<p class="rail-empty" style="padding:6px 0">No matching notes. Press Enter to use this as a web address.</p>';
              return;
            }
            list.innerHTML = hits.map((n) =>
              '<button type="button" class="dialog-choice" data-link-title="' + esc(n.title) + '">' +
              icon('note') + '<span><strong>' + esc(n.title) + '</strong>' +
              (n.folder ? '<small>' + esc(n.folder) + '</small>' : '') + '</span></button>'
            ).join('');
          };
          renderList('');
          inp.addEventListener('input', () => renderList(inp.value));
          inp.addEventListener('keydown', (e) => {
            if (e.key === 'Enter') {
              e.preventDefault();
              const raw = inp.value.trim();
              if (!raw) return;
              const exact = notes.find((n) => n.title.toLowerCase() === raw.toLowerCase());
              closeDialog(false);
              finish(exact ? '[[' + exact.title + ']]' : raw);
            }
          });
          list.addEventListener('click', (e) => {
            const btn = e.target.closest('[data-link-title]');
            if (!btn) return;
            const title = btn.dataset.linkTitle;
            closeDialog(false);
            finish('[[' + title + ']]');
          });
        },
      });
    });
  }
  window.MiniPickLink = pickLinkDialog;

  // ---------------------------------------------------------------- context menu

  function closeCtxMenu() {
    const m = $('#ctxMenu');
    if (m) m.remove();
  }

  function openCtxMenu(x, y, items) {
    closeCtxMenu();
    const el = document.createElement('div');
    el.className = 'ctx-menu';
    el.id = 'ctxMenu';
    el.innerHTML = items.map((it, i) => {
      if (it.sep) return '<div class="ctx-sep"></div>';
      if (it.head) return '<div class="ctx-head">' + esc(it.label) + '</div>';
      return '<button type="button" class="ctx-item' + (it.danger ? ' is-danger' : '') + '" data-ci="' + i + '">' +
        icon(it.icon || 'note') + '<span>' + esc(it.label) + '</span></button>';
    }).join('');
    document.body.appendChild(el);
    const r = el.getBoundingClientRect();
    el.style.left = Math.max(8, Math.min(x, window.innerWidth - r.width - 8)) + 'px';
    el.style.top = Math.max(8, Math.min(y, window.innerHeight - r.height - 8)) + 'px';
    el.addEventListener('click', (e) => {
      const b = e.target.closest('[data-ci]');
      if (!b) return;
      const it = items[parseInt(b.dataset.ci, 10)];
      closeCtxMenu();
      if (it && it.run) it.run();
    });
  }

  // ---------------------------------------------------------------- state

  const DEFAULTS = {
    scheme: 'system',
    theme: 'classic',
    uiFont: 'system',
    monoFont: 'mono',
    readFont: 'serif',
    zoom: '1',
    motion: 'system',
    editorSize: 15,
    previewSize: 17,
    width: 'normal',
    tabSize: 4,
    // Beginners start in the word-processor view; the toolbar replaces typing Markdown.
    wysiwyg: true,
  };
  const LS = { settings: 'mo.settings', tabs: 'mo.tabs', folders: 'mo.folders', split: 'mo.split', seenHelp: 'mo.seenHelp' };

  const S = {
    notes: [],
    folders: [],
    tags: [],
    tabs: [],
    active: -1,
    uid: 1,
    history: [],
    hIndex: -1,
    filter: null,           // { kind: 'tag' | 'folder', value }
    query: '',
    openFolders: new Set(['']),
    settings: { ...DEFAULTS },
    splitRatio: 0.5,
  };

  const activeTab = () => (S.active >= 0 ? S.tabs[S.active] : null);

  // ---------------------------------------------------------------- settings

  // Font choices are stacks, so an uninstalled font falls back cleanly.
  const FONTS = {
    ui: [
      { id: 'system', label: 'System UI', stack: "system-ui, -apple-system, 'Segoe UI Variable', 'Segoe UI', Roboto, sans-serif" },
      { id: 'inter', label: 'Inter', stack: "Inter, system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif" },
      { id: 'segoe', label: 'Segoe UI', stack: "'Segoe UI Variable', 'Segoe UI', system-ui, sans-serif" },
      { id: 'helvetica', label: 'Helvetica', stack: "'Helvetica Neue', Helvetica, Arial, sans-serif" },
      { id: 'verdana', label: 'Verdana', stack: "Verdana, Geneva, sans-serif" },
    ],
    mono: [
      { id: 'mono', label: 'Cascadia Mono', stack: "'Cascadia Mono', 'Cascadia Code', Consolas, 'SF Mono', Menlo, monospace" },
      { id: 'jetbrains', label: 'JetBrains Mono', stack: "'JetBrains Mono', 'Cascadia Mono', Consolas, monospace" },
      { id: 'fira', label: 'Fira Code', stack: "'Fira Code', 'Cascadia Code', Consolas, monospace" },
      { id: 'consolas', label: 'Consolas', stack: "Consolas, 'Courier New', monospace" },
      { id: 'sysmono', label: 'System mono', stack: "ui-monospace, 'SF Mono', Menlo, Consolas, monospace" },
    ],
    read: [
      { id: 'serif', label: 'Georgia', stack: "Georgia, 'Iowan Old Style', 'Palatino Linotype', Palatino, Cambria, serif" },
      { id: 'charter', label: 'Charter', stack: "Charter, 'Bitstream Charter', 'Sitka Text', Cambria, serif" },
      { id: 'palatino', label: 'Palatino', stack: "'Palatino Linotype', Palatino, 'Book Antiqua', Georgia, serif" },
      { id: 'sans', label: 'Sans serif', stack: '-' },
      { id: 'system', label: 'System UI', stack: "system-ui, -apple-system, 'Segoe UI', Roboto, sans-serif" },
    ],
  };

  const stackOf = (kind, id) => {
    const list = FONTS[kind];
    const hit = list.find((f) => f.id === id) || list[0];
    return hit.id === 'sans' ? 'var(--ui)' : hit.stack;
  };

  function loadSettings() {
    try { Object.assign(S.settings, JSON.parse(localStorage.getItem(LS.settings) || '{}')); } catch (e) {}
    // Older builds stored only "theme": dark|light|system. Move that to the scheme.
    if (['dark', 'light', 'system'].includes(S.settings.theme)) {
      S.settings.scheme = S.settings.theme;
      S.settings.theme = 'classic';
    }
    try { S.splitRatio = parseFloat(localStorage.getItem(LS.split)) || 0.5; } catch (e) {}
    try { S.openFolders = new Set(JSON.parse(localStorage.getItem(LS.folders) || '[""]')); } catch (e) {}
  }

  function saveSettings() {
    try { localStorage.setItem(LS.settings, JSON.stringify(S.settings)); } catch (e) {}
  }

  // ---------------------------------------------------------------- colour

  const themes = () => window.MO_THEMES || [];
  const themeById = (id) => themes().find((t) => t.id === id) || themes()[0];

  function rgbOf(hex) {
    const h = String(hex || '#000').trim();
    if (h.length === 4) return [parseInt(h[1] + h[1], 16), parseInt(h[2] + h[2], 16), parseInt(h[3] + h[3], 16)];
    return [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
  }

  const rgba = (hex, a) => {
    const [r, g, b] = rgbOf(hex);
    return 'rgba(' + r + ',' + g + ',' + b + ',' + a + ')';
  };

  // Moves a colour t of the way towards another, used to derive the faint tint.
  function blend(from, to, t) {
    const a = rgbOf(from), b = rgbOf(to);
    const c = a.map((v, i) => Math.round(v + (b[i] - v) * t));
    return '#' + c.map((v) => v.toString(16).padStart(2, '0')).join('');
  }

  function resolvedMode() {
    const s = S.settings.scheme || 'system';
    if (s !== 'system') return s;
    return matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
  }

  function applyPalette() {
    const root = document.documentElement;
    const mode = resolvedMode();
    root.setAttribute('data-theme', mode);

    const theme = themeById(S.settings.theme);
    const p = (theme && theme[mode]) || (theme && theme.dark);
    if (!p) return;

    const set = (k, v) => v && root.style.setProperty(k, v);
    set('--bg', p.bg);
    set('--surface', p.surface);
    set('--raised', p.raised);
    set('--border', p.border);
    set('--border-strong', p.strong);
    set('--text', p.text);
    set('--muted', p.muted);
    set('--accent', p.accent);
    set('--accent-soft', p.accent2 || p.accent);
    set('--code-bg', p.raised);
    set('--faint', blend(p.muted, p.bg, mode === 'dark' ? 0.45 : 0.42));
    set('--accent-wash', rgba(p.accent, mode === 'dark' ? 0.15 : 0.11));
    set('--mark-wash', rgba(p.accent, mode === 'dark' ? 0.26 : 0.18));
    set('--scrim', rgba(p.bg, mode === 'dark' ? 0.74 : 0.38));
    set('--ok', p.ok);
    set('--err', p.err);
  }

  function applySettings() {
    const root = document.documentElement;
    applyPalette();

    root.style.setProperty('--ui', stackOf('ui', S.settings.uiFont));
    root.style.setProperty('--mono', stackOf('mono', S.settings.monoFont));
    root.style.setProperty('--read', stackOf('read', S.settings.readFont));

    root.style.setProperty('--editor-size', S.settings.editorSize + 'px');
    root.style.setProperty('--preview-size', S.settings.previewSize + 'px');
    root.style.setProperty('--measure', { narrow: '620px', normal: '760px', wide: '960px', full: '100%' }[S.settings.width] || '760px');
    $('#editor').style.tabSize = String(S.settings.tabSize);
    $('#btnTheme').innerHTML = icon(resolvedMode() === 'dark' ? 'sun' : 'moon');

    // Zoom scales the whole shell; overlay panels zoom with it.
    document.body.style.zoom = String(S.settings.zoom || 1);

    const wantsReduced = S.settings.motion === 'system'
      ? matchMedia('(prefers-reduced-motion: reduce)').matches
      : S.settings.motion === 'always';
    root.setAttribute('data-motion', wantsReduced ? 'reduced' : 'full');

    applySplit();
    applyWysiwygState();
    if (window.GraphEngine && window.MiniGraph && window.MiniGraph.isOpen()) window.GraphEngine.recolor();
  }

  function applyWysiwygState() {
    const on = !!S.settings.wysiwyg;
    document.body.classList.toggle('is-wysiwyg', on);
    if ($('#wysiwygBar')) $('#wysiwygBar').hidden = !on;
    if ($('#wysiwygEditor')) $('#wysiwygEditor').hidden = !on;
    if ($('#btnWysiwyg')) {
      $('#btnWysiwyg').classList.toggle('is-on', on);
      $('#btnWysiwyg').setAttribute('aria-pressed', String(on));
      $('#btnWysiwyg').textContent = on ? 'Formatted' : 'Plain text';
      $('#btnWysiwyg').title = on
        ? 'Formatted writing mode is on. Click to switch to plain text (Ctrl+Shift+M)'
        : 'Plain text mode is on. Click to switch to formatted writing (Ctrl+Shift+M)';
    }
  }

  function applySplit() {
    const split = $('#split');
    if (!split) return;
    const a = $('#paneEditor'), b = $('#panePreview');
    const still = document.body.classList.contains('no-preview');
    if (still) { a.style.flex = '1 1 100%'; b.style.flex = ''; return; }
    const vertical = getComputedStyle(split).flexDirection === 'column';
    const pct = Math.min(0.85, Math.max(0.15, S.splitRatio)) * 100;
    a.style.flex = '0 0 ' + pct + '%';
    b.style.flex = '1 1 auto';
    a.style.height = vertical ? pct + '%' : '';
    b.style.height = vertical ? '' : '';
  }

  // ---------------------------------------------------------------- notes

  function wordCount(text) {
    const m = text.match(/[\p{L}\p{N}'’_-]+/gu);
    return m ? m.length : 0;
  }

  function folderOf(note) {
    const p = note.filePath || '';
    const i = p.lastIndexOf('/');
    return i < 0 ? '' : p.slice(0, i);
  }

  function buildTags() {
    const counts = new Map();
    for (const n of S.notes) for (const t of n.tags || []) counts.set(t, (counts.get(t) || 0) + 1);
    S.tags = [...counts.entries()].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0]));
  }

  async function loadNotes() {
    const [notes, folders] = await Promise.all([
      api('/api/notes'),
      api('/api/folders').catch(() => []),
    ]);
    S.notes = notes;
    S.folders = Array.isArray(folders) ? folders : [];
    buildTags();
    renderSidebar();
    renderSideFoot();
  }

  function openFolderAncestors(folderPath) {
    let acc = '';
    for (const seg of String(folderPath || '').split('/')) {
      if (!seg) continue;
      acc = acc ? acc + '/' + seg : seg;
      S.openFolders.add(acc);
    }
    try { localStorage.setItem(LS.folders, JSON.stringify([...S.openFolders])); } catch (e) {}
  }

  // ---------------------------------------------------------------- sidebar

  function highlight(text, q) {
    if (!q) return esc(text);
    const i = text.toLowerCase().indexOf(q.toLowerCase());
    if (i < 0) return esc(text);
    return esc(text.slice(0, i)) + '<mark>' + esc(text.slice(i, i + q.length)) + '</mark>' + esc(text.slice(i + q.length));
  }

  function passesFilter(note) {
    if (!S.filter) return true;
    if (S.filter.kind === 'tag') return (note.tags || []).includes(S.filter.value);
    if (S.filter.kind === 'folder') {
      const f = folderOf(note);
      return S.filter.value === '' ? true : f === S.filter.value || f.startsWith(S.filter.value + '/');
    }
    return true;
  }

  function visibleNotes() {
    const q = S.query.trim().toLowerCase();
    return S.notes
      .filter(passesFilter)
      .filter((n) => !q || n.title.toLowerCase().includes(q));
  }

  function noteRow(note, q, depth = 0) {
    const open = S.tabs.some((t) => t.id === note.id);
    const pad = depth > 0 ? ' style="padding-left:' + (22 + depth * 14) + 'px"' : '';
    return '<button class="row note-row' + (activeTab() && activeTab().id === note.id ? ' is-active' : '') +
      '" data-note="' + note.id + '"' + pad + ' title="' + esc(note.filePath || note.title) + '">' +
      icon('note') + '<span class="row-label">' + highlight(note.title, q) + '</span>' +
      (open ? '<span class="row-meta">open</span>' : '') + '</button>';
  }

  function buildFolderTree(notes, folderList, includeEmpty) {
    const root = { name: '', path: '', children: new Map(), notes: [] };
    const ensureNode = (folderPath) => {
      if (!folderPath) return root;
      let cur = root;
      let acc = '';
      for (const seg of folderPath.split('/')) {
        if (!seg) continue;
        acc = acc ? acc + '/' + seg : seg;
        if (!cur.children.has(seg)) {
          cur.children.set(seg, { name: seg, path: acc, children: new Map(), notes: [] });
        }
        cur = cur.children.get(seg);
      }
      return cur;
    };
    if (includeEmpty) {
      for (const f of folderList) ensureNode(f);
    }
    for (const n of notes) ensureNode(folderOf(n)).notes.push(n);
    return root;
  }

  function countTreeNotes(node) {
    let n = node.notes.length;
    for (const child of node.children.values()) n += countTreeNotes(child);
    return n;
  }

  function countTreeFolders(node) {
    let n = node.children.size;
    for (const child of node.children.values()) n += countTreeFolders(child);
    return n;
  }

  function renderFolderNode(node, depth, q) {
    let out = '';
    const childNames = [...node.children.keys()].sort((a, b) => a.localeCompare(b));
    for (const name of childNames) {
      const child = node.children.get(name);
      const open = S.openFolders.has(child.path);
      const pad = 8 + depth * 14;
      out += '<button class="row folder-row" style="padding-left:' + pad + 'px" data-folder="' +
        esc(child.path) + '" data-open="' + open + '" title="' + esc(child.path) + '">' +
        '<svg class="chev" aria-hidden="true"><use href="#i-chev"/></svg>' + icon('folder') +
        '<span class="row-label">' + esc(child.name) + '</span><span class="row-meta">' +
        countTreeNotes(child) + '</span></button>';
      if (open) {
        out += '<div class="folder-children">' + renderFolderNode(child, depth + 1, q) + '</div>';
      }
    }
    for (const n of node.notes) out += noteRow(n, q, depth);
    return out;
  }

  function renderSidebar() {
    const q = S.query.trim();
    const list = visibleNotes();
    const showEmptyFolders = !q && !S.filter;
    const folderTree = buildFolderTree(list, S.folders, showEmptyFolders);
    const totalFolders = countTreeFolders(folderTree);

    let tree = '';
    if (!list.length && !totalFolders) {
      tree = '<div class="side-empty">' + (q || S.filter ? 'No notes match this filter.' : 'No notes yet. Create one to begin.') + '</div>';
    } else {
      tree = renderFolderNode(folderTree, 0, q);
    }
    $('#secFolders').innerHTML = tree;

    // Tags
    $('#secTags').innerHTML = S.tags.length
      ? S.tags.map(([tag, count]) =>
        '<button class="row tag-row' + (S.filter && S.filter.kind === 'tag' && S.filter.value === tag ? ' is-active' : '') +
        '" data-tag="' + esc(tag) + '">' + icon('tag') +
        '<span class="row-label">#' + esc(tag) + '</span><span class="row-meta">' + count + '</span></button>').join('')
      : '<div class="side-empty">Add <code>#tag</code> anywhere in a note and it shows up here.</div>';

    // Recent
    $('#secRecent').innerHTML = S.notes.length
      ? S.notes.slice(0, 12).map((n) => noteRow(n, q)).join('')
      : '<div class="side-empty">Nothing yet.</div>';

    $('#countFolders').textContent = totalFolders ? String(totalFolders) : '';
    $('#countTags').textContent = S.tags.length ? String(S.tags.length) : '';
    $('#countNotes').textContent = S.notes.length ? String(S.notes.length) : '';

    const chipHost = $('#sideFilter');
    if (chipHost) {
      chipHost.hidden = !S.filter;
      if (S.filter) {
        const label = S.filter.kind === 'tag' ? '#' + S.filter.value : (S.filter.value || 'All notes');
        chipHost.innerHTML = '<button type="button" class="filter-chip" id="btnClearFilter" title="Clear filter">' +
          icon('filter') + '<span>' + esc(label) + '</span>' + icon('close') + '</button>';
      }
    }
  }

  function renderSideFoot() {
    const shown = visibleNotes().length;
    const label = S.filter
      ? (S.filter.kind === 'tag' ? '#' + S.filter.value : (S.filter.value || 'all notes'))
      : 'all notes';
    $('#sideFoot').textContent = shown + ' of ' + S.notes.length + ' notes · ' + label;
  }

  // ---------------------------------------------------------------- tabs

  function tabLabel(t) { return t.title.trim() || 'Untitled'; }

  function renderTabs() {
    const strip = $('#tabstrip');
    strip.innerHTML = S.tabs.map((t, i) => {
      const act = i === S.active ? ' is-active' : '';
      const dirty = t.dirty ? ' is-dirty' : '';
      return '<div class="tab' + act + dirty + '" role="tab" tabindex="' + (act ? '0' : '-1') + '" aria-selected="' + (!!act) + '" data-tab="' + i + '" title="' + esc(tabLabel(t)) + '">' +
        '<span class="tab-dot"></span>' +
        '<span class="tab-label">' + esc(tabLabel(t)) + '</span>' +
        '<button class="tab-close" data-close="' + i + '" aria-label="Close ' + esc(tabLabel(t)) + '">' + icon('close') + '</button>' +
        '</div>';
    }).join('') +
      (S.tabs.length ? '<button class="tab-add" type="button" data-tab-add="1" title="New note (Ctrl+T)" aria-label="New note">' + icon('plus') + '</button>' : '');
    const cur = $('.tab.is-active', strip);
    if (cur) cur.scrollIntoView({ block: 'nearest', inline: 'nearest' });
    persistTabs();
  }

  function persistTabs() {
    try {
      localStorage.setItem(LS.tabs, JSON.stringify({
        ids: S.tabs.map((t) => t.id).filter((x) => x != null),
        active: activeTab() ? activeTab().id : null,
      }));
    } catch (e) {}
  }

  function pushHistory(id) {
    if (id == null) return;
    if (S.history[S.hIndex] === id) return;
    S.history = S.history.slice(0, S.hIndex + 1);
    S.history.push(id);
    if (S.history.length > 80) S.history.shift();
    S.hIndex = S.history.length - 1;
  }

  function makeTab(note) {
    return {
      id: note ? note.id : null,
      title: note ? note.title : '',
      content: note ? note.content : '',
      savedTitle: note ? note.title : '',
      savedContent: note ? note.content : '',
      dirty: false,
      scrollEd: 0,
      scrollPrev: 0,
    };
  }

  async function openNote(id, opts) {
    if (id == null) return;
    const existing = S.tabs.findIndex((t) => t.id === id);
    if (existing >= 0) { activateTab(existing); return; }
    let note;
    try { note = await api('/api/notes/' + id); } catch (e) { toast('Could not open that note.', 'error'); return; }
    const tab = makeTab(note);
    const at = opts && opts.after != null ? opts.after : S.tabs.length;
    S.tabs.splice(at, 0, tab);
    S.active = at;
    pushHistory(id);
    renderTabs(); renderEditor(); renderSidebar(); renderSideFoot();
    if (window.MiniPlugins) {
      window.MiniPlugins.notifyNoteOpen({ id: note.id, title: note.title, content: note.content, filePath: note.filePath || '' });
    }
  }

  function newNote(opts) {
    const tab = makeTab(null);
    if (opts && opts.content) tab.content = opts.content;
    if (opts && opts.title) tab.title = opts.title;
    S.tabs.push(tab);
    S.active = S.tabs.length - 1;
    renderTabs(); renderEditor(); renderSidebar();
    $('#noteTitle').focus();
  }

  function activateTab(i) {
    if (i < 0 || i >= S.tabs.length) return;
    const prev = activeTab();
    if (prev) {
      prev.scrollEd = S.settings.wysiwyg && $('#wysiwygEditor') ? $('#wysiwygEditor').scrollTop : $('#editor').scrollTop;
      prev.scrollPrev = $('#preview').scrollTop;
    }
    S.active = i;
    renderTabs(); renderEditor(); renderSidebar();
    if (S.tabs[i].id != null) pushHistory(S.tabs[i].id);
  }

  function closeTab(i, force) {
    const tab = S.tabs[i];
    if (!tab) return;
    if (tab.dirty && !force) {
      confirmDialog({
        title: 'Close unsaved note?',
        bodyHtml: '<p><strong>' + esc(tabLabel(tab)) + '</strong> has unsaved changes. Closing it now discards them.</p>',
        confirmLabel: 'Discard and close',
        danger: true,
      }).then((ok) => {
        if (!ok) return;
        const idx = S.tabs.indexOf(tab);
        if (idx >= 0) closeTab(idx, true);
      });
      return;
    }
    S.tabs.splice(i, 1);
    if (!S.tabs.length) S.active = -1;
    else if (S.active >= S.tabs.length) S.active = S.tabs.length - 1;
    else if (i < S.active) S.active--;
    renderTabs(); renderEditor(); renderSidebar();
  }

  // ---------------------------------------------------------------- editor

  function renderEditor() {
    const tab = activeTab();
    const empty = !tab;
    $('#emptyState').hidden = !empty;
    $('#split').style.display = empty ? 'none' : 'flex';
    $('#noteTitle').value = tab ? tab.title : '';
    $('#editor').value = tab ? tab.content : '';
    $('#noteTitle').disabled = empty;
    $('#editor').disabled = empty;
    updateStatus();

    const crumbs = $('#crumbs');
    if (!tab) {
      crumbs.innerHTML = '<span>No note open</span>';
    } else {
      const f = tab.id != null ? folderOf(S.notes.find((n) => n.id === tab.id) || { filePath: '' }) : '';
      const segs = f ? f.split('/').filter(Boolean) : [];
      crumbs.innerHTML = segs.map((s) => '<span>' + esc(s) + '</span><span class="crumb-sep">/</span>').join('') +
        '<span class="crumb-last">' + esc(tabLabel(tab)) + '</span>';
    }

    $('#btnExport').disabled = empty;
    if (empty) {
      const recentHost = $('#emptyRecent');
      if (recentHost) {
        const recent = S.notes.slice(0, 6);
        recentHost.innerHTML = recent.length
          ? '<span class="empty-recent-label">Recent notes</span>' + recent.map((n) =>
            '<button type="button" class="empty-note-chip" data-recent="' + n.id + '">' + icon('note') + esc(n.title) + '</button>').join('')
          : '';
      }
      $('#preview').innerHTML = '';
      renderRail(null);
      updateStatus();
      return;
    }
    const preview = $('#preview');
    $('#editor').scrollTop = tab.scrollEd || 0;
    if (S.settings.wysiwyg && $('#wysiwygEditor') && window.MiniWysiwyg) {
      $('#wysiwygEditor').innerHTML = window.MiniWysiwyg.mdToHtml(tab.content);
      $('#wysiwygEditor').scrollTop = tab.scrollEd || 0;
      renderOutline();
    } else {
      renderPreviewNow();
    }
    renderRail(tab);
    preview.scrollTop = tab.scrollPrev || 0;
  }

  function syncFromWysiwyg() {
    const tab = activeTab();
    const el = $('#wysiwygEditor');
    if (!tab || !el || !window.MiniWysiwyg) return;
    tab.content = window.MiniWysiwyg.htmlToMd(el);
    $('#editor').value = tab.content;
    tab.dirty = tab.title !== tab.savedTitle || tab.content !== tab.savedContent;
    renderTabs();
    updateStatus();
    renderOutline();
    scheduleAutosave();
  }

  function toggleWysiwyg() {
    const tab = activeTab();
    if (S.settings.wysiwyg && tab && $('#wysiwygEditor') && window.MiniWysiwyg) {
      tab.content = window.MiniWysiwyg.htmlToMd($('#wysiwygEditor'));
      $('#editor').value = tab.content;
    }
    S.settings.wysiwyg = !S.settings.wysiwyg;
    saveSettings();
    applyWysiwygState();
    applySplit();
    if (tab) {
      if (S.settings.wysiwyg && $('#wysiwygEditor') && window.MiniWysiwyg) {
        $('#wysiwygEditor').innerHTML = window.MiniWysiwyg.mdToHtml(tab.content);
        renderOutline();
        $('#wysiwygEditor').focus();
      } else {
        renderPreviewNow();
        $('#editor').focus();
      }
    }
    toast(S.settings.wysiwyg ? 'Formatted writing on' : 'Plain text view on');
  }

  const schedulePreview = debounce(() => renderPreviewNow(), 120);
  const scheduleAutosave = debounce(() => autosave(), 1200);

  function onEditorInput(which) {
    const tab = activeTab();
    if (!tab) return;
    if (which === 'title') tab.title = $('#noteTitle').value;
    else tab.content = $('#editor').value;
    tab.dirty = tab.title !== tab.savedTitle || tab.content !== tab.savedContent;
    renderTabs();
    updateStatus();
    schedulePreview();
    scheduleAutosave();
    if (which === 'title') renderSidebar();
  }

  async function renderPreviewNow() {
    const tab = activeTab();
    if (!tab) return;
    const preview = $('#preview');
    const ratio = preview.scrollHeight > preview.clientHeight
      ? preview.scrollTop / (preview.scrollHeight - preview.clientHeight) : 0;
    try {
      const html = await api('/api/preview', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ content: tab.content }),
      });
      if (activeTab() !== tab) return;
      preview.innerHTML = html || '<p class="rail-empty">Nothing to preview yet.</p>';
      if (ratio > 0) preview.scrollTop = ratio * Math.max(0, preview.scrollHeight - preview.clientHeight);
    } catch (e) {
      preview.innerHTML = '<p class="rail-empty">Preview unavailable — is the server still running?</p>';
    }
    renderOutline();
  }

  async function autosave() {
    const tab = activeTab();
    if (!tab || !tab.dirty) return;

    // A brand-new note is created here too, so typing a few words and walking
    // away never loses the text. It is titled from its first line when blank.
    if (tab.id == null) {
      const firstLine = (tab.content || '').split('\n').map((l) => l.trim()).find(Boolean) || '';
      if (!tab.title.trim() && !firstLine) return;
      const title = tab.title.trim() || firstLine.replace(/^(?:#+\s*|[-*]\s*(?:\[[ xX]\]\s*)?)/, '').slice(0, 60) || 'Untitled';
      try {
        const res = await jsonPost('/api/notes', { title, content: tab.content });
        if (!res.id || res.id < 1) { setState('Autosave failed', true); return; }
        tab.id = res.id;
        tab.title = title;
        tab.savedTitle = title;
        tab.savedContent = tab.content;
        tab.dirty = false;
        if ($('#noteTitle').value === '') $('#noteTitle').value = title;
        pushHistory(res.id);
        renderTabs();
        await loadNotes();
        const crumb = $('#crumbs .crumb-last');
        if (crumb) crumb.textContent = title;
        updateStatus();
        renderRail(tab);
      } catch (e) {
        setState('Autosave failed', true);
      }
      return;
    }

    // An empty title keeps the old one, so a half-typed name never renames the file.
    const title = tab.title.trim() || tab.savedTitle;
    try {
      await jsonPost('/api/notes/' + tab.id, { title, content: tab.content }, 'PUT');
      tab.savedTitle = title;
      tab.savedContent = tab.content;
      tab.dirty = tab.title.trim() !== title || tab.content !== tab.savedContent;
      renderTabs();
      await loadNotes();
      updateStatus();
      renderRail(tab);
    } catch (e) {
      setState('Autosave failed', true);
    }
  }

  async function saveNote() {
    const tab = activeTab();
    if (!tab) return;
    if (S.settings.wysiwyg) syncFromWysiwyg();
    const title = tab.title.trim() || 'Untitled';
    const content = tab.content;
    try {
      if (tab.id == null) {
        const res = await jsonPost('/api/notes', { title, content });
        if (!res.id || res.id < 1) { toast('Save failed.', 'error'); return; }
        tab.id = res.id;
        pushHistory(res.id);
      } else {
        await jsonPost('/api/notes/' + tab.id, { title, content }, 'PUT');
      }
      tab.title = title; tab.savedTitle = title; tab.savedContent = content; tab.dirty = false;
      $('#noteTitle').value = title;
      renderTabs(); renderEditor(); await loadNotes();
      renderRail(tab);
      toast('Saved “' + title + '”');
    } catch (e) {
      toast('Save failed: ' + e.message, 'error');
    }
  }

  async function deleteNoteById(noteId) {
    const note = S.notes.find((n) => n.id === noteId);
    const label = note ? note.title : 'This note';
    const ok = await confirmDialog({
      title: 'Delete note?',
      bodyHtml: '<p><strong>' + esc(label) + '</strong> will be removed from disk. This cannot be undone.</p>',
      confirmLabel: 'Delete',
      danger: true,
    });
    if (!ok) return;
    try {
      await api('/api/notes/' + noteId, { method: 'DELETE' });
      const idx = S.tabs.findIndex((t) => t.id === noteId);
      if (idx >= 0) { S.tabs[idx].dirty = false; closeTab(idx, true); }
      await loadNotes();
      toast('Deleted “' + label + '”', 'ok');
    } catch (e) { toast('Delete failed.', 'error'); }
  }

  async function deleteNote() {
    const tab = activeTab();
    if (!tab || tab.id == null) { toast('Save the note before deleting it.'); return; }
    await deleteNoteById(tab.id);
  }

  // ---------------------------------------------------------------- rail

  function renderOutline() {
    const tab = activeTab();
    const host = $('#outline');
    if (!host) return;
    if (!tab) { host.innerHTML = '<span class="rail-empty">Headings appear here.</span>'; return; }
    const scope = S.settings.wysiwyg ? '#wysiwygEditor' : '#preview';
    const heads = $$(scope + ' h1, ' + scope + ' h2, ' + scope + ' h3, ' + scope + ' h4, ' + scope + ' h5, ' + scope + ' h6');
    if (!heads.length) { host.innerHTML = '<span class="rail-empty">No headings yet. Use the H1–H3 buttons above the page.</span>'; return; }
    host.innerHTML = heads.map((h, i) => {
      const lvl = parseInt(h.tagName.slice(1), 10);
      h.id = 'h-' + i;
      return '<button class="rail-item lvl-' + lvl + '" data-head="h-' + i + '" title="' + esc(h.textContent) + '">' +
        esc(h.textContent) + '</button>';
    }).join('');
  }

  async function renderRail(tab) {
    if (!$('#backlinks') || !$('#outlinks')) return;
    if (tab === null) {
      $('#backlinks').innerHTML = '<span class="rail-empty">Nothing links here yet.</span>';
      $('#outlinks').innerHTML = '<span class="rail-empty">No outgoing links.</span>';
      return;
    }
    if (tab.id == null) {
      $('#backlinks').innerHTML = '<span class="rail-empty">Save the note to collect links.</span>';
      $('#outlinks').innerHTML = '<span class="rail-empty">Save the note to collect links.</span>';
      return;
    }
    try {
      const [back, out] = await Promise.all([
        api('/api/notes/' + tab.id + '/backlinks'),
        api('/api/notes/' + tab.id + '/links'),
      ]);
      $('#backlinks').innerHTML = back.length
        ? back.map((n) => '<button class="rail-item" data-note="' + n.id + '">' + esc(n.title) + '</button>').join('')
        : '<span class="rail-empty">No other note links to this one yet.</span>';
      $('#outlinks').innerHTML = out.length
        ? out.map((n) => '<button class="rail-item" data-note="' + n.id + '">' + esc(n.title) + '</button>').join('')
        : '<span class="rail-empty">This note does not link to another note yet.</span>';
    } catch (e) {
      $('#backlinks').innerHTML = '<span class="rail-empty">Could not load links.</span>';
    }
  }

  // ---------------------------------------------------------------- status

  function setState(text, isError) {
    const el = $('#stState');
    el.textContent = text;
    el.classList.toggle('is-dirty', !!isError);
    el.classList.toggle('is-loading', text === 'Opening local notes…');
  }

  function updateStatus() {
    const tab = activeTab();
    const text = tab ? tab.content : '';
    $('#stWords').textContent = tab ? wordCount(text) + (wordCount(text) === 1 ? ' word' : ' words') : '0 words';
    $('#stChars').textContent = tab ? text.length + ' characters' : '0 characters';
    if (!tab) setState('Ready');
    else if (tab.dirty) setState('Unsaved changes');
    else setState(tab.id == null ? 'New note' : 'Saved');
    $('#stState').classList.toggle('is-dirty', !!(tab && tab.dirty));
  }

  // ---------------------------------------------------------------- palette

  const FUZZY_MAX = 40;

  function fuzzy(q, text) {
    const t = text.toLowerCase();
    const query = q.toLowerCase();
    if (!query) return { score: 0, idx: [] };
    let qi = 0, last = -2, score = 0;
    const idx = [];
    for (let i = 0; i < t.length && qi < query.length; i++) {
      if (t[i] === query[qi]) {
        idx.push(i);
        score += (i === last + 1 ? 6 : 0) + (i === 0 ? 10 : 0);
        if (i > 0 && /[\s\-_/]/.test(t[i - 1])) score += 4;
        last = i; qi++;
      }
    }
    if (qi < query.length) return null;
    score -= t.length * 0.06;
    return { score, idx };
  }

  function markMatches(text, idx) {
    if (!idx || !idx.length) return esc(text);
    const set = new Set(idx);
    let out = '';
    for (let i = 0; i < text.length; i++) {
      out += set.has(i) ? '<b>' + esc(text[i]) + '</b>' : esc(text[i]);
    }
    return out;
  }

  const ACTIONS = [
    { id: 'new', label: 'New note', hint: 'Ctrl T', icon: 'plus', run: () => newNote() },
    { id: 'daily', label: 'Open today\u2019s daily note', hint: '', icon: 'calendar', run: () => dailyNote() },
    { id: 'save', label: 'Save note', hint: 'Ctrl S', icon: 'note', run: () => saveNote() },
    { id: 'graph', label: 'Open graph view', hint: 'Ctrl G', icon: 'graph', run: () => Graph.open() },
    { id: 'theme', label: 'Toggle light / dark theme', hint: '', icon: 'sun', run: () => toggleTheme() },
    { id: 'preview', label: 'Toggle preview pane', hint: 'Ctrl P', icon: 'note', run: () => togglePreview() },
    { id: 'wysiwyg', label: 'Switch between formatted writing and plain text', hint: 'Ctrl Shift M', icon: 'note', run: () => toggleWysiwyg() },
    { id: 'sidebar', label: 'Toggle sidebar', hint: 'Ctrl B', icon: 'menu', run: () => toggleSidebar() },
    { id: 'settings', label: 'Open settings', hint: 'Ctrl ,', icon: 'gear', run: () => openSettings() },
    { id: 'help', label: 'Open help and guide', hint: 'F1', icon: 'help', run: () => openHelp() },
    { id: 'tour', label: 'Show the quick tour', hint: 'guided walkthrough', icon: 'book', run: () => startTour() },
    { id: 'export-pdf', label: 'Export as PDF', hint: '', icon: 'export', run: () => doExport('pdf') },
    { id: 'export-docx', label: 'Export as DOCX', hint: '', icon: 'export', run: () => doExport('docx') },
    { id: 'export-html', label: 'Export as HTML', hint: '', icon: 'export', run: () => doExport('html') },
    { id: 'export-md', label: 'Copy note as plain text', hint: '', icon: 'export', run: () => doExport('md') },
    { id: 'close', label: 'Close current tab', hint: 'Ctrl W', icon: 'close', run: () => closeTab(S.active) },
    { id: 'template', label: 'New note from template', hint: '', icon: 'note', run: () => newFromTemplate() },
    { id: 'move-folder', label: 'Move note to folder', hint: '', icon: 'folder', run: () => moveCurrentNoteToFolder() },
    { id: 'new-folder', label: 'New folder', hint: '', icon: 'folder', run: () => openFolderModal() },
    { id: 'delete', label: 'Delete current note', hint: '', icon: 'close', run: () => deleteNote() },
  ];

  const PAL = { items: [], current: 0, query: '' };
  const PAL_GROUPS = { note: 'Notes', action: 'Actions', plugin: 'Plugins' };

  function paletteItems(q) {
    const notes = [], actions = [], plugins = [];
    for (const a of ACTIONS) {
      const m = fuzzy(q, a.label);
      if (!m) continue;
      actions.push({ group: 'action', label: a.label, kind: a.hint || 'action', icon: a.icon, idx: m.idx, score: m.score + 20, run: a.run });
    }
    const pluginCmds = window.MiniPlugins ? window.MiniPlugins.commands() : [];
    for (const c of pluginCmds) {
      const m = fuzzy(q, c.label);
      if (!m) continue;
      plugins.push({ group: 'plugin', label: c.label, kind: 'plugin', icon: 'plug', idx: m.idx, score: m.score + 16, run: c.run });
    }
    for (const n of S.notes) {
      const m = fuzzy(q, n.title);
      if (!m) continue;
      const folder = folderOf(n);
      notes.push({ group: 'note', label: n.title, kind: folder || 'note', icon: 'note', idx: m.idx, score: m.score + 10, run: () => openNote(n.id) });
    }
    if (!q) {
      // With no query, show the useful order: notes, then commands, then plugins.
      return notes.concat(actions, plugins).slice(0, FUZZY_MAX);
    }
    const all = notes.concat(actions, plugins);
    all.sort((a, b) => b.score - a.score);
    return all.slice(0, FUZZY_MAX);
  }

  function renderPalette() {
    const list = $('#paletteList');
    const count = $('#paletteCount');
    if (count) count.textContent = PAL.items.length ? PAL.items.length + (PAL.items.length === 1 ? ' result' : ' results') : '';
    if (!PAL.items.length) {
      list.innerHTML = '<li class="palette-empty"><strong>No matches</strong><br>Try another word, or a command such as “new note”.</li>';
      return;
    }
    const grouped = !PAL.query;
    let html = '';
    let lastGroup = '';
    PAL.items.forEach((it, i) => {
      if (grouped && it.group !== lastGroup) {
        lastGroup = it.group;
        html += '<li class="palette-group" role="presentation">' + PAL_GROUPS[it.group] + '</li>';
      }
      html += '<li class="palette-item' + (i === PAL.current ? ' is-current' : '') + '" role="option" data-i="' + i + '" aria-selected="' + (i === PAL.current) + '">' +
        '<span class="pi-ico">' + icon(it.icon) + '</span>' +
        '<span class="pi-label">' + markMatches(it.label, it.idx) + '</span>' +
        (it.kind ? '<span class="pi-kind">' + esc(it.kind) + '</span>' : '') + '</li>';
    });
    list.innerHTML = html;
    const cur = list.querySelector('.is-current');
    if (cur) cur.scrollIntoView({ block: 'nearest' });
  }

  function openPalette() {
    const overlay = $('#paletteOverlay');
    if (!overlay.hidden) { closePalette(); return; }
    overlay.hidden = false;
    PAL.query = ''; PAL.current = 0;
    $('#paletteInput').value = '';
    PAL.items = paletteItems('');
    renderPalette();
    $('#paletteFoot').innerHTML = '<span><kbd>↑</kbd><kbd>↓</kbd> navigate</span><span><kbd>Enter</kbd> run</span><span><kbd>Esc</kbd> close</span><span class="pf-spacer"></span><span id="paletteCount"></span>';
    renderPalette();
    requestAnimationFrame(() => $('#paletteInput').focus());
  }

  function closePalette() {
    $('#paletteOverlay').hidden = true;
    $('#paletteInput').blur();
  }

  function runPaletteItem(i) {
    const it = PAL.items[i];
    if (!it) return;
    closePalette();
    it.run();
  }

  // ---------------------------------------------------------------- settings UI

  function fillSelect(el, items, value, labels) {
    el.innerHTML = items.map((it) => {
      const id = it.id != null ? it.id : it;
      const label = it.label != null ? it.label : (labels && labels[id]) || id;
      return '<option value="' + esc(id) + '">' + esc(label) + '</option>';
    }).join('');
    if (value != null) el.value = value;
  }

  function renderThemeGrid() {
    const host = $('#themeGrid');
    if (!host) return;
    const mode = resolvedMode();
    host.innerHTML = themes().map((t) => {
      const p = t[mode] || t.dark || {};
      const active = t.id === S.settings.theme;
      return '<button type="button" class="theme-card' + (active ? ' is-active' : '') + '" data-theme-id="' + esc(t.id) + '" role="option" aria-selected="' + active + '" title="' + esc(t.name) + '">' +
        '<span class="theme-prev" style="background:' + esc(p.bg || '') + '">' +
          '<span class="tp-bar" style="background:' + esc(p.raised || '') + ';border-right:1px solid ' + esc(p.border || 'transparent') + '"></span>' +
          '<span class="tp-dot" style="background:' + esc(p.accent || '') + '"></span>' +
          '<span class="tp-line" style="background:' + esc(p.text || '') + '"></span>' +
        '</span>' +
        '<span class="theme-name"><span>' + esc(t.name) + '</span><span class="tn-check">' + icon('check') + '</span></span>' +
      '</button>';
    }).join('');
    const meta = $('#themeMeta');
    if (meta) meta.textContent = themes().length + ' themes';
  }

  // Mirrors S.settings into every control in the settings window.
  function syncSettingsUI() {
    $$('#segScheme button').forEach((b) => {
      const on = b.dataset.scheme === S.settings.scheme;
      b.classList.toggle('is-active', on);
      b.setAttribute('aria-pressed', String(on));
    });
    renderThemeGrid();
    if ($('#aboutStats')) {
      const folderCount = S.folders.length;
      $('#aboutStats').textContent = S.notes.length + ' notes · ' + folderCount + ' folders · ' + S.tags.length + ' tags';
    }
  }

  function settingsTab(name) {
    if (typeof name !== 'string') name = 'appearance';
    $$('#settingsNav .settings-tab').forEach((t) => t.classList.toggle('is-active', t.dataset.settings === name));
    $$('#settingsPanes .settings-pane').forEach((p) => p.classList.toggle('is-active', p.dataset.pane === name));
    const panes = $('#settingsPanes');
    if (panes) panes.scrollTop = 0;
  }

  function openSettings(tab) {
    $('#settingsOverlay').hidden = false;
    fillSelect($('#setUiFont'), FONTS.ui, S.settings.uiFont);
    fillSelect($('#setMonoFont'), FONTS.mono, S.settings.monoFont);
    fillSelect($('#setReadFont'), FONTS.read, S.settings.readFont);
    $('#setZoom').value = S.settings.zoom;
    $('#setMotion').value = S.settings.motion;
    $('#setEditorSize').value = S.settings.editorSize;
    $('#setPreviewSize').value = S.settings.previewSize;
    $('#setWidth').value = S.settings.width;
    $('#setTabSize').value = S.settings.tabSize;
    $('#valEditorSize').textContent = S.settings.editorSize + 'px';
    $('#valPreviewSize').textContent = S.settings.previewSize + 'px';
    $('#valTabSize').textContent = S.settings.tabSize;
    syncSettingsUI();
    renderPluginSettings();
    settingsTab(tab || 'appearance');
    requestAnimationFrame(() => {
      const first = $('#settingsNav .is-active');
      if (first) first.focus();
    });
  }

  function renderPluginSettings() {
    const host = $('#pluginList');
    if (!host) return;
    if (!window.MiniPlugins) {
      host.innerHTML = '<div class="plugin-empty">Plugin host unavailable.</div>';
      return;
    }
    const list = window.MiniPlugins.list();
    if (!list.length) {
      host.innerHTML = '<div class="plugin-empty">No plugins found in <code>plugins/</code>. Add one under <code>plugins/&lt;id&gt;/plugin.json</code> to get started.</div>';
      return;
    }
    host.innerHTML = list.map((p) =>
      '<div class="set-row">' +
        '<div class="set-text"><span class="set-title">' + esc(p.name) + '</span>' +
        '<span class="set-desc">' + esc(p.description || p.id) + '</span></div>' +
        '<div class="plugin-meta">' +
          '<span class="plugin-ver">v' + esc(p.version) + '</span>' +
          '<button type="button" class="switch" role="switch" aria-checked="' + (!!p.enabled) + '" aria-label="Enable ' + esc(p.name) + '" data-plugin-toggle="' + esc(p.id) + '" data-enabled="' + p.enabled + '"><span></span></button>' +
        '</div>' +
      '</div>'
    ).join('');
  }

  function closeSettings() { $('#settingsOverlay').hidden = true; }

  function toggleTheme() {
    S.settings.scheme = resolvedMode() === 'dark' ? 'light' : 'dark';
    saveSettings();
    applySettings();
    if (!$('#settingsOverlay').hidden) syncSettingsUI();
    toast('Switched to ' + S.settings.scheme + ' mode');
  }

  // ---------------------------------------------------------------- help

  function showHelpPage(id) {
    $$('.help-tab').forEach((t) => t.classList.toggle('is-active', t.dataset.help === id));
    $$('.help-page').forEach((p) => p.classList.toggle('is-active', p.dataset.page === id));
    $('#helpPages').scrollTop = 0;
  }

  function openHelp() {
    $('#welcomeOverlay').hidden = true;
    $('#helpOverlay').hidden = false;
    showHelpPage('start');
  }

  function closeHelp() { $('#helpOverlay').hidden = true; }

  function showWelcome() {
    // The welcome card says the same things as the empty state; show one, not both.
    $('#emptyState').hidden = true;
    $('#welcomeOverlay').hidden = false;
    $('#btnWelcomeStart').focus();
  }

  function dismissWelcome() {
    $('#welcomeOverlay').hidden = true;
    if (!activeTab()) $('#emptyState').hidden = false;
    try { localStorage.setItem(LS.seenHelp, '1'); } catch (e) {}
  }

  // ------------------------------------------------------- guided tour

  const TOUR = [
    { sel: '#btnNew', title: 'Start here', text: 'Click New note to begin a page. What you type is saved by itself, so there is no Save button to forget.' },
    { sel: '#btnPalette', title: 'Find any note', text: 'Press Ctrl+K and type a few words. The same box also opens today\u2019s page and runs other actions.' },
    { sel: '#sidebar', title: 'Everything lives here', text: 'All your notes and folders are listed on the left. Right-click a note to move it, rename it or delete it.' },
    { sel: '#btnHelp', title: 'Help is one key away', text: 'Press F1 whenever you are stuck. You can replay this tour later from the search box: type "tour".' },
  ];
  let tourAt = 0;

  function layoutTour() {
    const step = TOUR[tourAt];
    const el = step && $(step.sel);
    if (!el) return;
    const r = el.getBoundingClientRect();
    const pad = 6;
    const x = Math.max(6, r.left - pad);
    const y = Math.max(6, r.top - pad);
    const sb = $('.statusbar');
    const maxBottom = sb ? sb.getBoundingClientRect().top - 4 : window.innerHeight - 8;
    const w = Math.min(r.width + pad * 2, window.innerWidth - x - 6);
    const h = Math.max(24, Math.min(r.height + pad * 2, maxBottom - y));

    const hole = $('#tourHole');
    hole.style.top = y + 'px';
    hole.style.left = x + 'px';
    hole.style.width = w + 'px';
    hole.style.height = h + 'px';

    const card = $('#tourCard');
    const gap = 14;
    const vh = window.innerHeight;
    const vw = window.innerWidth;
    const cw = card.offsetWidth;
    const ch = card.offsetHeight;

    let top;
    let left;
    const fitsBelow = r.bottom + gap + ch <= vh - 12;
    const fitsRight = r.right + gap + cw <= vw - 12;
    if (fitsBelow && r.height < vh * 0.5) {
      top = r.bottom + gap;
      left = r.left;
    } else if (fitsRight) {
      top = Math.min(Math.max(12, r.top), vh - ch - 12);
      left = r.right + gap;
    } else {
      top = Math.max(12, r.top - ch - gap);
      left = r.left;
    }
    left = Math.min(Math.max(12, left), vw - cw - 12);
    card.style.top = top + 'px';
    card.style.left = left + 'px';
  }

  function tourGoto(i) {
    tourAt = Math.max(0, Math.min(TOUR.length - 1, i));
    const step = TOUR[tourAt];
    $('#tourStep').textContent = (tourAt + 1) + ' of ' + TOUR.length;
    $('#tourTitle').textContent = step.title;
    $('#tourText').textContent = step.text;
    $('#btnTourBack').disabled = tourAt === 0;
    $('#btnTourNext').textContent = tourAt === TOUR.length - 1 ? 'Done' : 'Next';
    layoutTour();
  }

  function startTour() {
    tourAt = 0;
    $('#tour').hidden = false;
    tourGoto(0);
    setTimeout(layoutTour, 40);
    $('#btnTourNext').focus();
  }

  function endTour() {
    $('#tour').hidden = true;
    try { localStorage.setItem('mo.tourDone', '1'); } catch (e) {}
  }

  function togglePreview() {
    document.body.classList.toggle('no-preview');
    applySplit();
  }

  function toggleSidebar() {
    document.body.classList.toggle('no-sidebar');
  }

  // ---------------------------------------------------------------- export

  function openExport() {
    if (!activeTab()) { toast('Open a note first.'); return; }
    $('#exportOverlay').hidden = false;
  }

  async function doExport(format) {
    $('#exportOverlay').hidden = true;
    const tab = activeTab();
    if (!tab) { toast('Open a note first.'); return; }

    if (format === 'md') {
      try {
        await navigator.clipboard.writeText(tab.content);
        toast('Markdown copied to clipboard');
      } catch (e) {
        toast('Clipboard blocked by the browser.', 'error');
      }
      return;
    }

    if (tab.id == null) { await saveNote(); }
    const t = activeTab();
    if (!t || t.id == null) { toast('Save the note first.', 'error'); return; }

    const endpoints = {
      pdf: '/api/export/' + t.id,
      docx: '/api/export/' + t.id + '/docx',
      html: '/api/export/' + t.id + '/html',
    };
    const ep = endpoints[format];
    if (!ep) return;
    try {
      const res = await api(ep);
      if (!res.file) { toast(format.toUpperCase() + ' export failed.', 'error'); return; }
      download('/download/' + encodeURIComponent(res.file), res.file);
      toast('Exported ' + res.file);
    } catch (e) {
      toast('Export failed: ' + e.message, 'error');
    }
  }

  function download(href, name) {
    const a = document.createElement('a');
    a.href = href;
    a.download = name || '';
    document.body.appendChild(a);
    a.click();
    a.remove();
  }

  // ---------------------------------------------------------------- folders

  function openFolderModal() {
    const modal = $('#folderModal');
    if (!modal) return;
    $('#folderName').value = '';
    modal.hidden = false;
    requestAnimationFrame(() => $('#folderName').focus());
  }

  function closeFolderModal() {
    const modal = $('#folderModal');
    if (modal) modal.hidden = true;
  }

  async function submitCreateFolder() {
    const raw = ($('#folderName').value || '').trim();
    if (!raw) return;
    try {
      await jsonPost('/api/folders', { name: raw });
      openFolderAncestors(raw);
      closeFolderModal();
      await loadNotes();
      toast('Created folder “' + raw + '”');
    } catch (e) {
      toast('Folder creation failed', 'error');
    }
  }

  function moveNoteToFolder(noteId) {
    const note = S.notes.find((n) => n.id === noteId);
    if (!note) { toast('Save the note before moving it.'); return; }
    const current = folderOf(note);
    const folders = Array.from(new Set(S.folders)).sort((a, b) => a.localeCompare(b));
    const chips = [''].concat(folders).map((f) =>
      '<button type="button" class="dialog-chip" data-pick-folder="' + esc(f) + '">' + esc(f || 'Top level') + '</button>').join('');
    openDialog({
      title: 'Move note',
      bodyHtml: '<p>Choose a folder for <strong>' + esc(note.title) + '</strong>, or type a path.</p>' +
        '<input type="text" id="dialogFolderInput" value="' + esc(current) + '" placeholder="Folder path (e.g. a/b)" autocomplete="off" spellcheck="false">' +
        (folders.length ? '<div class="dialog-chips">' + chips + '</div>' : '') +
        '<p class="dialog-hint">Use slashes for nested folders. A new path creates the folder.</p>',
      actions: [
        { label: 'Cancel', kind: 'ghost' },
        { label: 'Move', kind: 'primary', onClick: async () => {
          const input = $('#dialogFolderInput');
          const trimmed = (input.value || '').trim();
          if (!trimmed) { toast('Enter a folder name first.', 'error'); input.focus(); return false; }
          try {
            await jsonPost('/api/notes/' + noteId + '/move', { folder: trimmed });
            openFolderAncestors(trimmed);
            await loadNotes();
            renderEditor();
            toast('Moved to ' + trimmed, 'ok');
          } catch (e) {
            toast('Move failed', 'error');
            return false;
          }
          return undefined;
        } },
      ],
      onMount() {
        const input = $('#dialogFolderInput');
        input.addEventListener('keydown', (e) => {
          if (e.key === 'Enter') { e.preventDefault(); $('#dialogActions .btn-primary').click(); }
        });
        const chipBox = $('#dialogBody .dialog-chips');
        if (chipBox) {
          chipBox.addEventListener('click', (e) => {
            const chip = e.target.closest('[data-pick-folder]');
            if (chip) { input.value = chip.dataset.pickFolder; input.focus(); }
          });
        }
      },
    });
  }

  async function moveCurrentNoteToFolder() {
    const tab = activeTab();
    if (!tab) { toast('Open a note first.'); return; }
    if (tab.id == null) await saveNote();
    const cur = activeTab();
    if (!cur || cur.id == null) return;
    await moveNoteToFolder(cur.id);
  }

  // Right-click menu for a note row in the sidebar.
  function openNoteMenu(noteId, x, y) {
    const note = S.notes.find((n) => n.id === noteId);
    if (!note) return;
    openCtxMenu(x, y, [
      { head: true, label: note.title },
      { label: 'Open', icon: 'note', run: () => openNote(noteId) },
      { label: 'Move to folder…', icon: 'folder', run: () => moveNoteToFolder(noteId) },
      { label: 'Copy a link to this note', icon: 'link', run: async () => {
        try {
          await navigator.clipboard.writeText('[[' + note.title + ']]');
          toast('Link copied. Paste it into another note.', 'ok');
        } catch (e) { toast('Clipboard blocked by the browser.', 'error'); }
      } },
      { sep: true },
      { label: 'Delete note', icon: 'trash', danger: true, run: () => deleteNoteById(noteId) },
    ]);
  }

  function promptRenameFolder(folderPath) {
    const base = folderPath.split('/').pop();
    const parent = folderPath.includes('/') ? folderPath.slice(0, folderPath.lastIndexOf('/')) : '';
    openDialog({
      title: 'Rename folder',
      bodyHtml: '<p>New name for <strong>' + esc(folderPath) + '</strong>' + (parent ? ' (inside ' + esc(parent) + ')' : '') + '.</p>' +
        '<input type="text" id="dialogFolderRename" value="' + esc(base) + '" autocomplete="off" spellcheck="false">' +
        '<p class="dialog-hint">Every note inside moves with the folder.</p>',
      actions: [
        { label: 'Cancel', kind: 'ghost' },
        { label: 'Rename', kind: 'primary', onClick: async () => {
          const name = ($('#dialogFolderRename').value || '').trim().replace(/^\/+|\/+$/g, '');
          if (!name || name.includes('/')) { toast('Enter a single folder name.', 'error'); return false; }
          const target = parent ? parent + '/' + name : name;
          if (target === folderPath) return undefined;
          try {
            await jsonPost('/api/folders/rename', { oldName: folderPath, newName: target });
            await loadNotes();
            toast('Renamed folder to ' + target, 'ok');
          } catch (e) {
            toast('Rename failed', 'error');
            return false;
          }
          return undefined;
        } },
      ],
      onMount() {
        const input = $('#dialogFolderRename');
        input.addEventListener('keydown', (e) => {
          if (e.key === 'Enter') { e.preventDefault(); $('#dialogActions .btn-primary').click(); }
        });
        input.select();
      },
    });
  }

  async function deleteFolderPrompt(folderPath) {
    const ok = await confirmDialog({
      title: 'Delete folder?',
      bodyHtml: '<p><strong>' + esc(folderPath) + '</strong> will be removed from disk. Only empty folders can be deleted.</p>',
      confirmLabel: 'Delete',
      danger: true,
    });
    if (!ok) return;
    try {
      await jsonPost('/api/folders/delete', { name: folderPath });
      S.openFolders.delete(folderPath);
      await loadNotes();
      toast('Deleted folder ' + folderPath, 'ok');
    } catch (e) {
      toast('Folder is not empty, or delete failed.', 'error');
    }
  }

  function openFolderMenu(folderPath, x, y) {
    openCtxMenu(x, y, [
      { head: true, label: folderPath },
      { label: 'Rename folder…', icon: 'pencil', run: () => promptRenameFolder(folderPath) },
      { label: 'Delete folder', icon: 'trash', danger: true, run: () => deleteFolderPrompt(folderPath) },
    ]);
  }

  // ---------------------------------------------------------------- daily + templates

  async function dailyNote() {
    try {
      const res = await jsonPost('/api/daily', {});
      await loadNotes();
      if (res.id) await openNote(res.id);
      toast('Daily note: ' + (res.title || 'today'));
    } catch (e) { toast('Could not open the daily note.', 'error'); }
  }

  async function newFromTemplate() {
    let templates = [];
    try { templates = await api('/api/templates'); } catch (e) {}
    if (!templates.length) { toast('No templates yet. Add a .md file in templates/.'); return; }
    let picked = null;
    openDialog({
      title: 'New note from template',
      bodyHtml: '<p>Pick a starting point. Placeholders like <code>{{title}}</code> and <code>{{date}}</code> are filled in for you.</p>' +
        '<div class="dialog-choices">' + templates.map((t, i) =>
          '<button type="button" class="dialog-choice" data-tpl="' + i + '">' +
          icon('note') + '<span><strong>' + esc(t.name.replace(/\.md$/i, '')) + '</strong><small>' +
          esc((t.content || '').split('\n').find((l) => l.trim()) || 'Empty template') + '</small></span></button>').join('') +
        '</div>',
      actions: [{ label: 'Cancel', kind: 'ghost' }],
      onMount() {
        $('#dialogBody').addEventListener('click', (e) => {
          const choice = e.target.closest('[data-tpl]');
          if (!choice) return;
          const t = templates[parseInt(choice.dataset.tpl, 10)];
          if (!t) return;
          picked = t;
          closeDialog(false);
          newNote({ content: fillTemplate(t.content, t.name.replace(/\.md$/i, '')), title: t.name.replace(/\.md$/i, '') });
        });
      },
    });
    return picked;
  }

  // {{title}} {{date}} {{time}} — filled once, when the note is created.
  function fillTemplate(text, title) {
    const now = new Date();
    const pad = (n) => String(n).padStart(2, '0');
    const date = now.getFullYear() + '-' + pad(now.getMonth() + 1) + '-' + pad(now.getDate());
    const time = pad(now.getHours()) + ':' + pad(now.getMinutes());
    return text
      .replace(/\{\{date\}\}/g, date)
      .replace(/\{\{time\}\}/g, time)
      .replace(/\{\{title\}\}/g, title || '');
  }

  // ---------------------------------------------------------------- graph glue

  const Graph = {
    isOpen() { return !$('#graphOverlay').hidden; },
    open: async function () {
      const overlay = $('#graphOverlay');
      if (!overlay.hidden) { this.close(); return; }
      overlay.hidden = false;
      try {
        const g = await api('/api/graph');
        $('#graphStats').textContent = g.nodes.length + ' notes · ' + g.edges.length + ' links';
        window.GraphEngine.mount($('#graphCanvas'), g.nodes, g.edges, {
          onOpen: (id) => { Graph.close(); openNote(id); },
        });
      } catch (e) {
        overlay.hidden = true;
        toast('Could not load the graph.', 'error');
      }
    },
    close: function () {
      $('#graphOverlay').hidden = true;
      window.GraphEngine.unmount();
    },
    recolor() { window.GraphEngine.recolor(); },
    relayout() { window.GraphEngine.relayout(); },
    filter(q) { window.GraphEngine.filter(q); },
  };
  window.MiniGraph = Graph;

  // ---------------------------------------------------------------- split drag

  function wireGutter() {
    const gutter = $('#gutter');
    const split = $('#split');
    let dragging = false;

    const move = (e) => {
      if (!dragging) return;
      const rect = split.getBoundingClientRect();
      const vertical = getComputedStyle(split).flexDirection === 'column';
      const pt = vertical ? e.clientY - rect.top : e.clientX - rect.left;
      const total = vertical ? rect.height : rect.width;
      S.splitRatio = Math.min(0.85, Math.max(0.15, pt / total));
      applySplit();
    };
    const up = () => {
      if (!dragging) return;
      dragging = false;
      gutter.classList.remove('is-dragging');
      try { localStorage.setItem(LS.split, String(S.splitRatio)); } catch (e) {}
      document.removeEventListener('mousemove', move);
      document.removeEventListener('mouseup', up);
    };

    gutter.addEventListener('mousedown', (e) => {
      e.preventDefault();
      dragging = true;
      gutter.classList.add('is-dragging');
      document.addEventListener('mousemove', move);
      document.addEventListener('mouseup', up);
    });
    gutter.addEventListener('dblclick', () => {
      S.splitRatio = 0.5;
      applySplit();
      try { localStorage.setItem(LS.split, '0.5'); } catch (e) {}
    });
  }

  // ---------------------------------------------------------------- events

  function wire() {
    // topbar
    $('#btnSidebar').onclick = toggleSidebar;
    $('#btnGraph').onclick = () => Graph.open();
    $('#btnExport').onclick = openExport;
    $('#btnTheme').onclick = toggleTheme;
    $('#btnSettings').onclick = () => openSettings('appearance');
    $('#btnPalette').onclick = openPalette;
    if ($('#btnWysiwyg')) $('#btnWysiwyg').onclick = toggleWysiwyg;

    // sidebar
    $('#btnNew').onclick = () => newNote();
    if ($('#btnNewEmpty')) $('#btnNewEmpty').onclick = () => newNote();
    if ($('#btnPaletteEmpty')) $('#btnPaletteEmpty').onclick = openPalette;
    if ($('#btnDailyEmpty')) $('#btnDailyEmpty').onclick = dailyNote;
    $('#btnDaily').onclick = dailyNote;
    $('#sideSearch').addEventListener('input', debounce((e) => {
      S.query = e.target.value;
      renderSidebar(); renderSideFoot();
    }, 90));

    $('#sideFilter').addEventListener('click', (e) => {
      if (e.target.closest('.filter-chip')) {
        S.filter = null;
        renderSidebar(); renderSideFoot();
      }
    });

    if ($('#emptyRecent')) {
      $('#emptyRecent').addEventListener('click', (e) => {
        const chip = e.target.closest('[data-recent]');
        if (chip) openNote(parseInt(chip.dataset.recent, 10));
      });
    }

    $('#sidebar').addEventListener('click', (e) => {
      const folder = e.target.closest('[data-folder]');
      if (folder) {
        const f = folder.dataset.folder;
        if (S.openFolders.has(f)) S.openFolders.delete(f); else S.openFolders.add(f);
        try { localStorage.setItem(LS.folders, JSON.stringify([...S.openFolders])); } catch (err) {}
        renderSidebar();
        return;
      }
      const tag = e.target.closest('[data-tag]');
      if (tag) {
        const v = tag.dataset.tag;
        S.filter = S.filter && S.filter.kind === 'tag' && S.filter.value === v ? null : { kind: 'tag', value: v };
        renderSidebar(); renderSideFoot();
        return;
      }
      const note = e.target.closest('[data-note]');
      if (note) openNote(parseInt(note.dataset.note, 10));
    });

    $('#sidebar').addEventListener('contextmenu', (e) => {
      const note = e.target.closest('[data-note]');
      if (note) {
        e.preventDefault();
        openNoteMenu(parseInt(note.dataset.note, 10), e.clientX, e.clientY);
        return;
      }
      const folder = e.target.closest('[data-folder]');
      if (folder) {
        e.preventDefault();
        openFolderMenu(folder.dataset.folder, e.clientX, e.clientY);
      }
    });

    // Clicking anywhere outside the context menu dismisses it.
    document.addEventListener('mousedown', (e) => {
      const m = $('#ctxMenu');
      if (m && !m.contains(e.target)) closeCtxMenu();
    });
    document.addEventListener('scroll', closeCtxMenu, true);

    if ($('#btnNewFolder')) $('#btnNewFolder').onclick = openFolderModal;
    if ($('#btnCancelFolder')) $('#btnCancelFolder').onclick = closeFolderModal;
    if ($('#btnCreateFolder')) $('#btnCreateFolder').onclick = submitCreateFolder;
    if ($('#folderName')) {
      $('#folderName').addEventListener('keydown', (e) => {
        if (e.key === 'Enter') { e.preventDefault(); submitCreateFolder(); }
        else if (e.key === 'Escape') { e.preventDefault(); closeFolderModal(); }
      });
    }
    if ($('#folderModal')) {
      $('#folderModal').addEventListener('mousedown', (e) => { if (e.target.id === 'folderModal') closeFolderModal(); });
    }

    // sidebar section collapse
    $$('.side-head').forEach((head) => {
      const section = head.closest('.side-section');
      const setOpen = (open) => {
        section.dataset.open = String(open);
        head.setAttribute('aria-expanded', String(open));
      };
      setOpen(section.dataset.section !== 'recent');
      head.onclick = () => setOpen(section.dataset.open !== 'true');
    });

    // tabs
    $('#tabstrip').addEventListener('mousedown', (e) => {
      if (e.button === 2) return;
      const close = e.target.closest('[data-close]');
      if (close) { e.stopPropagation(); closeTab(parseInt(close.dataset.close, 10)); return; }
      if (e.target.closest('[data-tab-add]')) { newNote(); return; }
      const tab = e.target.closest('[data-tab]');
      if (tab) activateTab(parseInt(tab.dataset.tab, 10));
    });
    $('#tabstrip').addEventListener('contextmenu', (e) => {
      const tabEl = e.target.closest('[data-tab]');
      if (!tabEl) return;
      e.preventDefault();
      const t = S.tabs[parseInt(tabEl.dataset.tab, 10)];
      if (!t || t.id == null) return;
      openNoteMenu(t.id, e.clientX, e.clientY);
    });
    $('#tabstrip').addEventListener('auxclick', (e) => {
      if (e.button !== 1) return;
      const tab = e.target.closest('[data-tab]');
      if (tab) closeTab(parseInt(tab.dataset.tab, 10));
    });

    // editor
    $('#noteTitle').addEventListener('input', () => onEditorInput('title'));
    // Enter jumps from the title into the body, the way a beginner expects.
    $('#noteTitle').addEventListener('keydown', (e) => {
      if (e.key === 'Enter') {
        e.preventDefault();
        const target = S.settings.wysiwyg ? $('#wysiwygEditor') : $('#editor');
        if (target) target.focus();
      }
    });
    $('#editor').addEventListener('input', () => onEditorInput('content'));
    $('#editor').addEventListener('keydown', (e) => {
      if (e.key === 'Tab' && !e.shiftKey && !e.ctrlKey && !e.altKey) {
        e.preventDefault();
        const el = e.target;
        const pad = ' '.repeat(S.settings.tabSize);
        const s = el.selectionStart, t = el.selectionEnd;
        el.value = el.value.slice(0, s) + pad + el.value.slice(t);
        el.selectionStart = el.selectionEnd = s + pad.length;
        onEditorInput('content');
      }
    });

    // wysiwyg editor
    if ($('#wysiwygBar')) {
      $('#wysiwygBar').addEventListener('mousedown', (e) => {
        if (e.target.closest('[data-wcmd]')) e.preventDefault(); // preserve editor selection
      });
      $('#wysiwygBar').addEventListener('click', (e) => {
        const btn = e.target.closest('[data-wcmd]');
        if (btn && window.MiniWysiwyg) {
          window.MiniWysiwyg.applyCommand(btn.dataset.wcmd, $('#wysiwygEditor'), syncFromWysiwyg);
        }
      });
    }
    if ($('#wysiwygEditor')) {
      const we = $('#wysiwygEditor');
      we.addEventListener('input', syncFromWysiwyg);
      we.addEventListener('change', (e) => {
        if (e.target && e.target.type === 'checkbox') {
          if (e.target.checked) e.target.setAttribute('checked', '');
          else e.target.removeAttribute('checked');
          syncFromWysiwyg();
        }
      });
      we.addEventListener('keydown', (e) => {
        const mod = e.ctrlKey || e.metaKey;
        if (mod && !e.shiftKey && e.key.toLowerCase() === 'i' && window.MiniWysiwyg) {
          e.preventDefault();
          window.MiniWysiwyg.applyCommand('italic', we, syncFromWysiwyg);
          return;
        }
        if (mod && e.shiftKey && e.key.toLowerCase() === 'b' && window.MiniWysiwyg) {
          e.preventDefault();
          window.MiniWysiwyg.applyCommand('bold', we, syncFromWysiwyg);
          return;
        }
        if (window.MiniWysiwyg) window.MiniWysiwyg.handleShortcutKey(e, we, syncFromWysiwyg);
      });
      we.addEventListener('paste', (e) => {
        e.preventDefault();
        const text = (e.clipboardData || window.clipboardData).getData('text/plain');
        document.execCommand('insertText', false, text);
        syncFromWysiwyg();
      });
      we.addEventListener('click', (e) => {
        const link = e.target.closest('.wikilink[data-wiki]');
        if (link && (e.ctrlKey || e.metaKey)) {
          e.preventDefault();
          const raw = link.dataset.wiki.split('|')[0];
          const match = S.notes.find((n) => n.title === raw);
          if (match) openNote(match.id);
        }
      });
    }

    // preview: scroll sync + click to source line + wikilinks
    const editor = $('#editor');
    const preview = $('#preview');
    editor.addEventListener('scroll', () => {
      const max = preview.scrollHeight - preview.clientHeight;
      if (max <= 0) return;
      const emax = editor.scrollHeight - editor.clientHeight;
      if (emax <= 0) return;
      preview.scrollTop = (editor.scrollTop / emax) * max;
    }, { passive: true });

    preview.addEventListener('click', (e) => {
      const link = e.target.closest('.wikilink[data-id]');
      if (link) { e.preventDefault(); openNote(parseInt(link.dataset.id, 10)); return; }
      const chip = e.target.closest('.ntag');
      if (chip) {
        const v = chip.dataset.tag;
        S.filter = S.filter && S.filter.kind === 'tag' && S.filter.value === v ? null : { kind: 'tag', value: v };
        renderSidebar(); renderSideFoot();
        return;
      }
      const block = e.target.closest('[data-line]');
      if (!block) return;
      const line = parseInt(block.dataset.line, 10);
      if (!isFinite(line)) return;
      const lines = editor.value.split('\n');
      let off = 0;
      for (let i = 0; i < Math.min(line - 1, lines.length); i++) off += lines[i].length + 1;
      editor.focus();
      editor.selectionStart = editor.selectionEnd = off;
      const lh = parseFloat(getComputedStyle(editor).lineHeight) || 22;
      editor.scrollTop = Math.max(0, (line - 3) * lh);
      block.classList.remove('is-flash');
      void block.offsetWidth;
      block.classList.add('is-flash');
    });

    // rail
    if ($('#rail')) {
      $('#rail').addEventListener('click', (e) => {
        const note = e.target.closest('[data-note]');
        if (note) { openNote(parseInt(note.dataset.note, 10)); return; }
        const head = e.target.closest('[data-head]');
        if (head) {
          const target = document.getElementById(head.dataset.head);
          if (target) {
            const box = S.settings.wysiwyg ? $('#wysiwygEditor') : $('#preview');
            const top = target.offsetTop - box.offsetTop - 12;
            box.scrollTo({ top, behavior: 'smooth' });
          }
        }
      });
    }

    // palette
    $('#paletteInput').addEventListener('input', (e) => {
      PAL.query = e.target.value.trim();
      PAL.current = 0;
      PAL.items = paletteItems(PAL.query);
      renderPalette();
    });
    $('#paletteInput').addEventListener('keydown', (e) => {
      if (e.key === 'ArrowDown') { e.preventDefault(); PAL.current = Math.min(PAL.items.length - 1, PAL.current + 1); renderPalette(); }
      else if (e.key === 'ArrowUp') { e.preventDefault(); PAL.current = Math.max(0, PAL.current - 1); renderPalette(); }
      else if (e.key === 'Enter') { e.preventDefault(); runPaletteItem(PAL.current); }
      else if (e.key === 'Escape') { e.preventDefault(); closePalette(); }
    });
    $('#paletteList').addEventListener('click', (e) => {
      const item = e.target.closest('[data-i]');
      if (item) runPaletteItem(parseInt(item.dataset.i, 10));
    });
    $('#paletteOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'paletteOverlay') closePalette(); });

    // settings
    if ($('#btnSettingsClose')) $('#btnSettingsClose').onclick = closeSettings;
    $('#settingsOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'settingsOverlay') closeSettings(); });
    if ($('#settingsNav')) {
      $('#settingsNav').addEventListener('click', (e) => {
        const tab = e.target.closest('[data-settings]');
        if (tab) settingsTab(tab.dataset.settings);
      });
    }
    if ($('#segScheme')) {
      $('#segScheme').addEventListener('click', (e) => {
        const btn = e.target.closest('[data-scheme]');
        if (!btn) return;
        S.settings.scheme = btn.dataset.scheme;
        saveSettings(); applySettings(); syncSettingsUI();
      });
    }
    if ($('#themeGrid')) {
      $('#themeGrid').addEventListener('click', (e) => {
        const card = e.target.closest('[data-theme-id]');
        if (!card) return;
        S.settings.theme = card.dataset.themeId;
        saveSettings(); applySettings(); syncSettingsUI();
        const t = themeById(S.settings.theme);
        toast('Theme: ' + (t ? t.name : S.settings.theme));
      });
    }
    $('#setUiFont').onchange = (e) => { S.settings.uiFont = e.target.value; saveSettings(); applySettings(); };
    $('#setMonoFont').onchange = (e) => { S.settings.monoFont = e.target.value; saveSettings(); applySettings(); };
    $('#setReadFont').onchange = (e) => { S.settings.readFont = e.target.value; saveSettings(); applySettings(); };
    $('#setZoom').onchange = (e) => { S.settings.zoom = e.target.value; saveSettings(); applySettings(); };
    $('#setMotion').onchange = (e) => { S.settings.motion = e.target.value; saveSettings(); applySettings(); };
    $('#setEditorSize').oninput = (e) => { S.settings.editorSize = +e.target.value; $('#valEditorSize').textContent = e.target.value + 'px'; applySettings(); };
    $('#setEditorSize').onchange = saveSettings;
    $('#setPreviewSize').oninput = (e) => { S.settings.previewSize = +e.target.value; $('#valPreviewSize').textContent = e.target.value + 'px'; applySettings(); };
    $('#setPreviewSize').onchange = saveSettings;
    $('#setWidth').onchange = (e) => { S.settings.width = e.target.value; saveSettings(); applySettings(); };
    $('#setTabSize').oninput = (e) => { S.settings.tabSize = +e.target.value; $('#valTabSize').textContent = e.target.value; applySettings(); };
    $('#setTabSize').onchange = saveSettings;
    if ($('#btnHelpFromSettings')) $('#btnHelpFromSettings').onclick = () => { closeSettings(); openHelp(); };
    if ($('#pluginList')) {
      $('#pluginList').addEventListener('click', async (e) => {
        const btn = e.target.closest('[data-plugin-toggle]');
        if (!btn || !window.MiniPlugins) return;
        const id = btn.dataset.pluginToggle;
        const next = btn.dataset.enabled !== 'true';
        await window.MiniPlugins.setEnabled(id, next);
        renderPluginSettings();
        toast((next ? 'Enabled ' : 'Disabled ') + id);
      });
    }

    // help
    $('#btnHelp').onclick = openHelp;
    if ($('#btnHelpClose')) $('#btnHelpClose').onclick = closeHelp;
    $('#helpOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'helpOverlay') closeHelp(); });
    if ($('#helpNav')) {
      $('#helpNav').addEventListener('click', (e) => {
        const tab = e.target.closest('[data-help]');
        if (tab) showHelpPage(tab.dataset.help);
      });
    }
    $('#btnWelcomeStart').onclick = () => {
      const firstRun = !localStorage.getItem('mo.tourDone');
      dismissWelcome();
      if (firstRun) startTour(); else newNote();
    };
    if ($('#btnWelcomeHelp')) $('#btnWelcomeHelp').onclick = () => { dismissWelcome(); openHelp(); };
    $('#welcomeOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'welcomeOverlay') dismissWelcome(); });

    // walkthrough
    if ($('#tour')) {
      $('#btnTourNext').onclick = () => { if (tourAt >= TOUR.length - 1) endTour(); else tourGoto(tourAt + 1); };
      $('#btnTourBack').onclick = () => tourGoto(tourAt - 1);
      $('#btnTourSkip').onclick = endTour;
      window.addEventListener('resize', () => { if (!$('#tour').hidden) layoutTour(); });
      document.addEventListener('keydown', (e) => {
        if ($('#tour').hidden) return;
        if (e.key === 'Escape') { e.stopPropagation(); endTour(); }
        else if (e.key === 'Enter' || e.key === 'ArrowRight') { e.preventDefault(); $('#btnTourNext').click(); }
        else if (e.key === 'ArrowLeft') { e.preventDefault(); $('#btnTourBack').click(); }
      }, true);
    }

    // export
    $('#exportOverlay').addEventListener('click', (e) => {
      const item = e.target.closest('[data-format]');
      if (item) doExport(item.dataset.format);
      else if (e.target.id === 'exportOverlay') $('#exportOverlay').hidden = true;
    });

    // graph
    if ($('#btnGraphClose')) $('#btnGraphClose').onclick = () => Graph.close();
    $('#graphOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'graphOverlay') Graph.close(); });
    if ($('#btnRelayout')) $('#btnRelayout').onclick = () => Graph.relayout();
    if ($('#graphSearch')) $('#graphSearch').addEventListener('input', debounce((e) => Graph.filter(e.target.value), 90));
    window.addEventListener('resize', debounce(() => { if (Graph.isOpen()) Graph.relayout(); }, 150));

    // shared dialog
    if ($('#dialogOverlay')) {
      $('#dialogOverlay').addEventListener('mousedown', (e) => { if (e.target.id === 'dialogOverlay') closeDialog(true); });
      if ($('#dialogClose')) $('#dialogClose').onclick = () => closeDialog(true);
    }

    // keyboard
    document.addEventListener('keydown', onKeydown);

    // system theme follow
    matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => {
      if (S.settings.scheme === 'system') { applySettings(); syncSettingsUI(); }
    });

    // warn before losing unsaved work
    window.addEventListener('beforeunload', (e) => {
      if (S.tabs.some((t) => t.dirty)) { e.preventDefault(); e.returnValue = ''; }
    });
  }

  function anyOverlayOpen() {
    return ['#paletteOverlay', '#settingsOverlay', '#exportOverlay', '#graphOverlay', '#helpOverlay', '#welcomeOverlay', '#folderModal', '#dialogOverlay']
      .some((id) => $(id) && !$(id).hidden);
  }

  function onKeydown(e) {
    const mod = e.ctrlKey || e.metaKey;

    if (e.key === 'Escape') {
      if ($('#ctxMenu')) { closeCtxMenu(); return; }
      if ($('#dialogOverlay') && !$('#dialogOverlay').hidden) { closeDialog(true); return; }
      if ($('#folderModal') && !$('#folderModal').hidden) { closeFolderModal(); return; }
      if (!$('#welcomeOverlay').hidden) { dismissWelcome(); return; }
      if (!$('#helpOverlay').hidden) { closeHelp(); return; }
      if (!$('#paletteOverlay').hidden) { closePalette(); return; }
      if (!$('#exportOverlay').hidden) { $('#exportOverlay').hidden = true; return; }
      if (!$('#settingsOverlay').hidden) { closeSettings(); return; }
      if (!$('#graphOverlay').hidden) { Graph.close(); return; }
      return;
    }

    // Don't run global shortcuts while typing into a dialog or the folder modal.
    if ($('#dialogOverlay') && !$('#dialogOverlay').hidden) return;

    if (e.key === 'F1' || (mod && e.key === '/')) { e.preventDefault(); openHelp(); return; }

    if (mod && e.key.toLowerCase() === 'k') { e.preventDefault(); openPalette(); return; }
    if (mod && e.key === ',') { e.preventDefault(); openSettings(); return; }
    if (mod && e.key.toLowerCase() === 's') { e.preventDefault(); saveNote(); return; }
    if (mod && e.key.toLowerCase() === 'g') { e.preventDefault(); Graph.open(); return; }
    if (mod && e.key.toLowerCase() === 'b') { e.preventDefault(); toggleSidebar(); return; }
    if (mod && e.key.toLowerCase() === 'p') { e.preventDefault(); togglePreview(); return; }
    if (mod && e.shiftKey && e.key.toLowerCase() === 'm') { e.preventDefault(); toggleWysiwyg(); return; }
    if (mod && e.key.toLowerCase() === 'e') { e.preventDefault(); openExport(); return; }
    if (mod && e.key.toLowerCase() === 't') { e.preventDefault(); newNote(); return; }
    if (mod && e.key.toLowerCase() === 'w') { e.preventDefault(); closeTab(S.active); return; }

    if (mod && e.key === 'Tab') {
      e.preventDefault();
      if (!S.tabs.length) return;
      activateTab((S.active + (e.shiftKey ? S.tabs.length - 1 : 1)) % S.tabs.length);
      return;
    }
    if (mod && /^[1-9]$/.test(e.key)) {
      e.preventDefault();
      activateTab(parseInt(e.key, 10) - 1);
      return;
    }
    if (e.altKey && e.key === 'ArrowLeft') { e.preventDefault(); historyStep(-1); return; }
    if (e.altKey && e.key === 'ArrowRight') { e.preventDefault(); historyStep(1); return; }

    if (anyOverlayOpen()) return;

    // "/" opens the palette unless typing
    const tag = (document.activeElement && document.activeElement.tagName) || '';
    if (e.key === '/' && tag !== 'INPUT' && tag !== 'TEXTAREA') {
      e.preventDefault(); openPalette();
    }
  }

  async function historyStep(dir) {
    const next = S.hIndex + dir;
    if (next < 0 || next >= S.history.length) return;
    S.hIndex = next;
    const id = S.history[next];
    const idx = S.tabs.findIndex((t) => t.id === id);
    if (idx >= 0) activateTab(idx);
    else await openNote(id);
  }

  // ---------------------------------------------------------------- boot

  async function restoreTabs() {
    let saved = null;
    try { saved = JSON.parse(localStorage.getItem(LS.tabs) || 'null'); } catch (e) {}
    if (!saved || !saved.ids || !saved.ids.length) {
      const first = S.notes[0];
      if (first) await openNote(first.id);
      renderTabs(); renderEditor();
      return;
    }
    const alive = new Set(S.notes.map((n) => n.id));
    for (const id of saved.ids.slice(0, 8)) {
      if (!alive.has(id)) continue;
      try {
        const note = await api('/api/notes/' + id);
        S.tabs.push(makeTab(note));
      } catch (e) {}
    }
    if (!S.tabs.length) {
      if (S.notes[0]) await openNote(S.notes[0].id);
    } else {
      const wanted = S.tabs.findIndex((t) => t.id === saved.active);
      S.active = wanted >= 0 ? wanted : 0;
    }
    renderTabs(); renderEditor(); renderSidebar(); renderSideFoot();
  }

  function cueWorkspaceReady() {
    if (document.documentElement.dataset.motion === 'reduced') return;
    const targets = [$('.tab.is-active'), $('#secFolders .note-row.is-active')].filter(Boolean);
    targets.forEach((el) => el.classList.add('is-opening'));
    if (targets.length) setTimeout(() => targets.forEach((el) => el.classList.remove('is-opening')), 300);
  }

  async function boot() {
    loadSettings();
    applySettings();
    wire();
    wireGutter();
    setState('Opening local notes…');
    try {
      await loadNotes();
    } catch (e) {
      setState('Server unavailable', true);
      toast('Server not reachable. Is Mini-Obsidian still running?', 'error');
      return;
    }
    await restoreTabs();
    if (activeTab()) renderRail(activeTab());
    updateStatus();
    cueWorkspaceReady();
    if (window.MiniPlugins) {
      await window.MiniPlugins.init({
        getActiveNote() {
          const tab = activeTab();
          if (!tab) return null;
          const meta = tab.id != null ? S.notes.find((n) => n.id === tab.id) : null;
          return { id: tab.id, title: tab.title, content: tab.content, filePath: meta ? (meta.filePath || '') : '' };
        },
        insertText(text) {
          const tab = activeTab();
          if (!tab) return;
          if (S.settings.wysiwyg && $('#wysiwygEditor') && window.MiniWysiwyg) {
            tab.content = text + tab.content;
            $('#editor').value = tab.content;
            $('#wysiwygEditor').innerHTML = window.MiniWysiwyg.mdToHtml(tab.content);
            syncFromWysiwyg();
          } else {
            const el = $('#editor');
            const s = el.selectionStart || 0, t = el.selectionEnd || 0;
            el.value = el.value.slice(0, s) + text + el.value.slice(t);
            el.selectionStart = el.selectionEnd = s + text.length;
            onEditorInput('content');
          }
        },
        replaceContent(content) {
          const tab = activeTab();
          if (!tab) return;
          tab.content = String(content == null ? '' : content);
          $('#editor').value = tab.content;
          if (S.settings.wysiwyg && $('#wysiwygEditor') && window.MiniWysiwyg) {
            $('#wysiwygEditor').innerHTML = window.MiniWysiwyg.mdToHtml(tab.content);
            syncFromWysiwyg();
          } else {
            onEditorInput('content');
          }
        },
        toast,
      });
    }
    if (!localStorage.getItem(LS.seenHelp)) showWelcome();
  }

  document.addEventListener('DOMContentLoaded', boot);
})();
