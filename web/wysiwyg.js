/* Mini-Obsidian — WYSIWYG Markdown engine (contenteditable <-> Markdown).
   Pure browser JS, zero dependencies, fully offline. */
(function (root) {
  'use strict';

  function escHtml(s) {
    return String(s == null ? '' : s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function safeUrl(url) {
    const u = String(url || '').trim();
    if (!u) return '';
    const lower = u.toLowerCase();
    if (lower.startsWith('javascript:') || lower.startsWith('data:') ||
        lower.startsWith('vbscript:') || lower.startsWith('file:')) return '';
    return u;
  }

  function inlineToHtml(raw) {
    const slots = [];
    const hold = (html) => {
      slots.push(html);
      return '\x01' + (slots.length - 1) + '\x01';
    };

    let s = escHtml(raw);

    // 1. Inline code first so markers inside stay literal.
    s = s.replace(/`([^`]+)`/g, (_, code) => hold('<code>' + code + '</code>'));

    // 2. Wiki links [[Title]] / [[Title|alias]].
    s = s.replace(/\[\[([^\]]+)\]\]/g, (_, inner) => {
      const bar = inner.indexOf('|');
      const label = bar >= 0 ? inner.slice(bar + 1) : inner;
      return hold('<a class="wikilink" data-wiki="' + inner + '" title="Ctrl+Click to open">' + label + '</a>');
    });

    // 3. Standard links [text](url).
    s = s.replace(/\[([^\]]+)\]\(([^)]+)\)/g, (m, label, url) => {
      const clean = safeUrl(url.replace(/&amp;/g, '&'));
      if (!clean) return label;
      return hold('<a href="' + escHtml(clean) + '" title="' + escHtml(clean) + '">' + label + '</a>');
    });

    // 4. Bold, strike, italic.
    s = s.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
    s = s.replace(/~~([^~]+)~~/g, '<del>$1</del>');
    s = s.replace(/(^|[^*])\*([^*\n]+)\*/g, '$1<em>$2</em>');

    // 5. Inline #tags.
    s = s.replace(/(^|[\s(])#([A-Za-z0-9_/-]+)/g, (m, pre, tag) => {
      if (tag.endsWith('/')) return m;
      return pre + hold('<span class="ntag">#' + tag + '</span>');
    });

    return s.replace(/\x01(\d+)\x01/g, (_, idx) => slots[Number(idx)] || '');
  }

  function isHr(line) {
    const s = line.trim();
    if (s.length < 3) return false;
    const ch = s[0];
    if (ch !== '-' && ch !== '*' && ch !== '_') return false;
    for (let i = 0; i < s.length; i++) if (s[i] !== ch && s[i] !== ' ') return false;
    return true;
  }

  function isTableRow(line) {
    const t = line.trim();
    return t.length >= 2 && t.startsWith('|') && t.endsWith('|');
  }

  function isTableSep(line) {
    const t = line.trim();
    return isTableRow(t) && /\|[\s:-]*-[\s:-]*\|/.test(t) && /^[\s|:-]+$/.test(t);
  }

  function splitCells(line) {
    const t = line.trim().slice(1, -1);
    return t.split('|').map((c) => c.trim());
  }

  function mdToHtml(md) {
    const text = String(md || '').replace(/\r\n?/g, '\n');
    if (!text.trim()) return '<p><br></p>';

    const lines = text.split('\n');
    const out = [];
    let i = 0;

    while (i < lines.length) {
      const line = lines[i];
      const t = line.trim();

      if (!t) { i++; continue; }

      // Fenced code block
      if (t.startsWith('```')) {
        const lang = t.slice(3).trim();
        const codeLines = [];
        i++;
        while (i < lines.length && !lines[i].trim().startsWith('```')) {
          codeLines.push(lines[i]);
          i++;
        }
        if (i < lines.length) i++;
        const attr = lang ? ' data-lang="' + escHtml(lang) + '"' : '';
        out.push('<pre' + attr + '><code>' + escHtml(codeLines.join('\n')) + '</code></pre>');
        continue;
      }

      // Table
      if (i + 1 < lines.length && isTableRow(line) && isTableSep(lines[i + 1])) {
        const headers = splitCells(line);
        let html = '<table><thead><tr>';
        for (const h of headers) html += '<th>' + inlineToHtml(h) + '</th>';
        html += '</tr></thead><tbody>';
        i += 2;
        while (i < lines.length && isTableRow(lines[i])) {
          const row = splitCells(lines[i]);
          html += '<tr>';
          for (let c = 0; c < headers.length; c++) {
            html += '<td>' + inlineToHtml(row[c] || '') + '</td>';
          }
          html += '</tr>';
          i++;
        }
        html += '</tbody></table>';
        out.push(html);
        continue;
      }

      // Horizontal rule
      if (isHr(line)) {
        out.push('<hr>');
        i++;
        continue;
      }

      // Heading
      const hm = line.match(/^(#{1,6})\s+(.*)$/);
      if (hm) {
        const lvl = hm[1].length;
        out.push('<h' + lvl + '>' + inlineToHtml(hm[2].trim()) + '</h' + lvl + '>');
        i++;
        continue;
      }

      // Blockquote
      if (t.startsWith('>')) {
        const qLines = [];
        while (i < lines.length && lines[i].trim().startsWith('>')) {
          qLines.push(lines[i].trim().replace(/^>\s?/, ''));
          i++;
        }
        out.push('<blockquote><p>' + qLines.map(inlineToHtml).join('<br>') + '</p></blockquote>');
        continue;
      }

      // Unordered / Task / Ordered list
      const isBullet = (s) => /^[-*+]\s+/.test(s.trim());
      const isOrdered = (s) => /^\d+[.)]\s+/.test(s.trim());
      if (isBullet(line) || isOrdered(line)) {
        const ordered = isOrdered(line);
        const tag = ordered ? 'ol' : 'ul';
        let html = '<' + tag + '>';
        while (i < lines.length && (ordered ? isOrdered(lines[i]) : isBullet(lines[i]))) {
          const itemRaw = lines[i].trim().replace(ordered ? /^\d+[.)]\s+/ : /^[-*+]\s+/, '');
          const tm = !ordered && itemRaw.match(/^\[([ xX])\]\s*(.*)$/);
          if (tm) {
            const checked = tm[1] !== ' ' ? ' checked' : '';
            html += '<li class="task"><input type="checkbox"' + checked + '><span>' + inlineToHtml(tm[2]) + '</span></li>';
          } else {
            html += '<li>' + inlineToHtml(itemRaw) + '</li>';
          }
          i++;
        }
        html += '</' + tag + '>';
        out.push(html);
        continue;
      }

      // Paragraph
      const pLines = [];
      while (i < lines.length) {
        const cur = lines[i];
        const ct = cur.trim();
        if (!ct || ct.startsWith('```') || isHr(cur) || /^(#{1,6})\s+/.test(cur) ||
            ct.startsWith('>') || isBullet(cur) || isOrdered(cur) ||
            (i + 1 < lines.length && isTableRow(cur) && isTableSep(lines[i + 1]))) break;
        pLines.push(inlineToHtml(ct));
        i++;
      }
      if (pLines.length) out.push('<p>' + pLines.join('<br>') + '</p>');
    }

    return out.length ? out.join('') : '<p><br></p>';
  }

  function cleanSpaces(s) {
    return String(s || '').replace(/\u00A0/g, ' ').replace(/\u200B/g, '');
  }

  function inlineFromNode(node) {
    if (!node) return '';
    if (node.nodeType === 3) return cleanSpaces(node.nodeValue);
    if (node.nodeType !== 1) return '';

    const tag = node.tagName;
    if (tag === 'BR') return '\n';
    if (tag === 'INPUT') return '';

    if (tag === 'CODE' && (!node.parentElement || node.parentElement.tagName !== 'PRE')) {
      const code = cleanSpaces(node.textContent);
      return code ? '`' + code + '`' : '';
    }
    if (tag === 'A') {
      const wiki = node.getAttribute('data-wiki');
      if (wiki) return '[[' + wiki + ']]';
      const href = node.getAttribute('href') || '';
      const label = childrenInline(node).trim();
      return href ? '[' + (label || href) + '](' + href + ')' : label;
    }
    if (tag === 'SPAN' && node.classList && node.classList.contains('ntag')) {
      return cleanSpaces(node.textContent).trim();
    }

    const inner = childrenInline(node);
    if (tag === 'STRONG' || tag === 'B') return inner.trim() ? '**' + inner + '**' : inner;
    if (tag === 'EM' || tag === 'I') return inner.trim() ? '*' + inner + '*' : inner;
    if (tag === 'DEL' || tag === 'S' || tag === 'STRIKE') return inner.trim() ? '~~' + inner + '~~' : inner;
    return inner;
  }

  function childrenInline(el) {
    let out = '';
    for (const child of el.childNodes) out += inlineFromNode(child);
    return out;
  }

  function stripSentinelBr(s) {
    return s.replace(/\n$/, '');
  }

  function listToMd(listEl, indent) {
    const ordered = listEl.tagName === 'OL';
    const lines = [];
    let num = 1;
    for (const li of listEl.children) {
      if (li.tagName !== 'LI') continue;
      const cb = li.querySelector('input[type="checkbox"]');
      const nested = [];
      let text = '';
      for (const ch of li.childNodes) {
        if (ch.nodeType === 1 && (ch.tagName === 'UL' || ch.tagName === 'OL')) {
          nested.push(listToMd(ch, indent + '  '));
        } else {
          text += inlineFromNode(ch);
        }
      }
      text = stripSentinelBr(text).trim();
      let prefix;
      if (cb || (li.classList && li.classList.contains('task'))) {
        prefix = indent + '- ' + (cb && cb.checked ? '[x] ' : '[ ] ');
      } else if (ordered) {
        prefix = indent + (num++) + '. ';
      } else {
        prefix = indent + '- ';
      }
      lines.push(prefix + text);
      for (const n of nested) if (n) lines.push(n);
    }
    return lines.join('\n');
  }

  function tableToMd(tableEl) {
    const rows = Array.from(tableEl.querySelectorAll('tr'));
    if (!rows.length) return '';
    const matrix = rows.map((tr) =>
      Array.from(tr.children).map((cell) => stripSentinelBr(childrenInline(cell)).replace(/\n+/g, ' ').trim())
    );
    const cols = Math.max(...matrix.map((r) => r.length), 1);
    const padRow = (r) => {
      const cells = [];
      for (let c = 0; c < cols; c++) cells.push(r[c] || '');
      return '| ' + cells.join(' | ') + ' |';
    };
    const out = [padRow(matrix[0]), '| ' + Array(cols).fill('---').join(' | ') + ' |'];
    for (let r = 1; r < matrix.length; r++) out.push(padRow(matrix[r]));
    return out.join('\n');
  }

  function blocksFromElement(el) {
    const blocks = [];
    for (const node of el.childNodes) {
      if (node.nodeType === 3) {
        const t = cleanSpaces(node.nodeValue).trim();
        if (t) blocks.push(t);
        continue;
      }
      if (node.nodeType !== 1) continue;

      const tag = node.tagName;
      if (tag === 'HR') { blocks.push('---'); continue; }
      if (/^H[1-6]$/.test(tag)) {
        const lvl = Number(tag[1]);
        const txt = stripSentinelBr(childrenInline(node)).replace(/\n+/g, ' ').trim();
        if (txt) blocks.push('#'.repeat(lvl) + ' ' + txt);
        continue;
      }
      if (tag === 'PRE') {
        const lang = node.getAttribute('data-lang') || '';
        const codeEl = node.querySelector('code') || node;
        const code = cleanSpaces(codeEl.textContent).replace(/\n+$/, '');
        blocks.push('```' + lang + '\n' + code + '\n```');
        continue;
      }
      if (tag === 'BLOCKQUOTE') {
        const inner = blocksFromElement(node);
        const text = inner.length ? inner.join('\n\n') : stripSentinelBr(childrenInline(node)).trim();
        const quoted = text.split('\n').map((l) => (l ? '> ' + l : '>')).join('\n');
        if (quoted) blocks.push(quoted);
        continue;
      }
      if (tag === 'UL' || tag === 'OL') {
        const lm = listToMd(node, '');
        if (lm) blocks.push(lm);
        continue;
      }
      if (tag === 'TABLE') {
        const tm = tableToMd(node);
        if (tm) blocks.push(tm);
        continue;
      }
      if (tag === 'P' || tag === 'DIV') {
        const hasBlockChild = Array.from(node.children).some((c) =>
          /^(P|DIV|H[1-6]|UL|OL|BLOCKQUOTE|PRE|TABLE|HR)$/.test(c.tagName)
        );
        if (hasBlockChild) {
          blocks.push(...blocksFromElement(node));
        } else {
          const txt = stripSentinelBr(childrenInline(node)).trim();
          if (txt) blocks.push(txt);
        }
        continue;
      }
      const fallback = stripSentinelBr(inlineFromNode(node)).trim();
      if (fallback) blocks.push(fallback);
    }
    return blocks;
  }

  function htmlToMd(rootEl) {
    if (!rootEl) return '';
    return blocksFromElement(rootEl).join('\n\n');
  }

  // Places caret inside a node.
  function placeCaretAtEnd(el) {
    const sel = window.getSelection();
    if (!sel) return;
    const range = document.createRange();
    range.selectNodeContents(el);
    range.collapse(false);
    sel.removeAllRanges();
    sel.addRange(range);
  }

  function currentBlock(editorEl) {
    const sel = window.getSelection();
    if (!sel || !sel.rangeCount) return null;
    let node = sel.anchorNode;
    while (node && node !== editorEl) {
      if (node.nodeType === 1 && /^(P|DIV|H[1-6]|LI|BLOCKQUOTE)$/.test(node.tagName)) return node;
      node = node.parentNode;
    }
    return null;
  }

  // Live Markdown shortcut triggers on Space / Enter.
  function handleShortcutKey(e, editorEl, onChanged) {
    if (e.key === 'Tab' && !e.shiftKey && !e.ctrlKey && !e.altKey) {
      e.preventDefault();
      document.execCommand('insertText', false, '  ');
      onChanged();
      return true;
    }

    if (e.key === ' ' && !e.ctrlKey && !e.altKey && !e.metaKey) {
      const block = currentBlock(editorEl);
      if (!block || (block.tagName !== 'P' && block.tagName !== 'DIV')) return false;
      const sel = window.getSelection();
      if (!sel || !sel.isCollapsed) return false;

      const preRange = document.createRange();
      preRange.selectNodeContents(block);
      preRange.setEnd(sel.anchorNode, sel.anchorOffset);
      const before = cleanSpaces(preRange.toString());

      let action = null;
      if (/^#{1,6}$/.test(before)) action = { type: 'heading', level: before.length };
      else if (before === '>') action = { type: 'quote' };
      else if (before === '-' || before === '*') action = { type: 'ul' };
      else if (/^\d+\.$/.test(before)) action = { type: 'ol' };
      else if (before === '- [ ]' || before === '[]') action = { type: 'task' };

      if (!action) return false;
      e.preventDefault();
      preRange.deleteContents();

      if (action.type === 'heading') {
        document.execCommand('formatBlock', false, 'h' + action.level);
      } else if (action.type === 'quote') {
        document.execCommand('formatBlock', false, 'blockquote');
      } else if (action.type === 'ul') {
        document.execCommand('insertUnorderedList');
      } else if (action.type === 'ol') {
        document.execCommand('insertOrderedList');
      } else if (action.type === 'task') {
        const ul = document.createElement('ul');
        const li = document.createElement('li');
        li.className = 'task';
        const cb = document.createElement('input');
        cb.type = 'checkbox';
        const span = document.createElement('span');
        span.innerHTML = '\u200B';
        li.appendChild(cb);
        li.appendChild(span);
        ul.appendChild(li);
        block.replaceWith(ul);
        placeCaretAtEnd(span);
      }
      onChanged();
      return true;
    }

    if (e.key === 'Enter' && !e.shiftKey && !e.ctrlKey && !e.altKey) {
      const block = currentBlock(editorEl);
      if (block && (block.tagName === 'P' || block.tagName === 'DIV') &&
          cleanSpaces(block.textContent).trim() === '---') {
        e.preventDefault();
        const hr = document.createElement('hr');
        const p = document.createElement('p');
        p.innerHTML = '<br>';
        block.replaceWith(hr, p);
        placeCaretAtEnd(p);
        onChanged();
        return true;
      }
      if (block && block.tagName === 'LI' && block.classList.contains('task')) {
        const text = cleanSpaces(block.textContent).trim();
        if (!text) {
          e.preventDefault();
          const p = document.createElement('p');
          p.innerHTML = '<br>';
          const list = block.parentElement;
          block.remove();
          if (list && !list.children.length) list.replaceWith(p);
          else if (list) list.after(p);
          placeCaretAtEnd(p);
          onChanged();
          return true;
        }
        e.preventDefault();
        const nextLi = document.createElement('li');
        nextLi.className = 'task';
        const cb = document.createElement('input');
        cb.type = 'checkbox';
        const span = document.createElement('span');
        span.innerHTML = '\u200B';
        nextLi.appendChild(cb);
        nextLi.appendChild(span);
        block.after(nextLi);
        placeCaretAtEnd(span);
        onChanged();
        return true;
      }
    }

    if (e.key === 'Backspace') {
      const block = currentBlock(editorEl);
      if (block && /^H[1-6]$/.test(block.tagName) && !cleanSpaces(block.textContent).trim()) {
        e.preventDefault();
        document.execCommand('formatBlock', false, 'p');
        onChanged();
        return true;
      }
    }

    return false;
  }

  function applyCommand(cmd, editorEl, onChanged) {
    editorEl.focus();
    switch (cmd) {
      case 'h1':
      case 'h2':
      case 'h3':
      case 'p':
      case 'blockquote':
        document.execCommand('formatBlock', false, cmd);
        break;
      case 'bold':
        document.execCommand('bold');
        break;
      case 'italic':
        document.execCommand('italic');
        break;
      case 'strike':
        document.execCommand('strikeThrough');
        break;
      case 'ul':
        document.execCommand('insertUnorderedList');
        break;
      case 'ol':
        document.execCommand('insertOrderedList');
        break;
      case 'hr':
        document.execCommand('insertHorizontalRule');
        break;
      case 'code': {
        const sel = window.getSelection();
        if (!sel || !sel.rangeCount) break;
        const range = sel.getRangeAt(0);
        const text = range.toString() || 'code';
        const code = document.createElement('code');
        code.textContent = text;
        range.deleteContents();
        range.insertNode(code);
        placeCaretAtEnd(code);
        break;
      }
      case 'task': {
        const ul = document.createElement('ul');
        const li = document.createElement('li');
        li.className = 'task';
        const cb = document.createElement('input');
        cb.type = 'checkbox';
        const span = document.createElement('span');
        span.innerHTML = '<br>';
        li.appendChild(cb);
        li.appendChild(span);
        ul.appendChild(li);
        const block = currentBlock(editorEl);
        if (block && block.parentElement === editorEl && !cleanSpaces(block.textContent).trim()) {
          block.replaceWith(ul);
        } else if (block && block.parentElement === editorEl) {
          block.after(ul);
        } else {
          editorEl.appendChild(ul);
        }
        placeCaretAtEnd(span);
        break;
      }
      case 'link': {
        const sel = window.getSelection();
        const selected = sel ? sel.toString() : '';
        const savedRange = (sel && sel.rangeCount) ? sel.getRangeAt(0).cloneRange() : null;
        const insertTarget = (target) => {
          if (!target) return;
          const t = target.trim();
          if (!t) return;
          editorEl.focus();
          const curSel = window.getSelection();
          if (savedRange && curSel) {
            curSel.removeAllRanges();
            curSel.addRange(savedRange);
          }
          const wm = t.match(/^\[\[([^\]]+)\]\]$/);
          if (wm) {
            const inner = wm[1];
            const bar = inner.indexOf('|');
            const label = selected || (bar >= 0 ? inner.slice(bar + 1) : inner);
            const a = document.createElement('a');
            a.className = 'wikilink';
            a.setAttribute('data-wiki', selected && bar < 0 ? inner + '|' + selected : inner);
            a.title = 'Ctrl+Click to open';
            a.textContent = label;
            if (curSel && curSel.rangeCount) {
              const r = curSel.getRangeAt(0);
              r.deleteContents();
              r.insertNode(a);
              placeCaretAtEnd(a);
            } else {
              editorEl.appendChild(a);
              placeCaretAtEnd(a);
            }
          } else {
            const clean = safeUrl(t);
            if (!clean) return;
            if (selected && savedRange) document.execCommand('createLink', false, clean);
            else {
              const a = document.createElement('a');
              a.href = clean;
              a.textContent = clean;
              if (curSel && curSel.rangeCount) {
                const r = curSel.getRangeAt(0);
                r.deleteContents();
                r.insertNode(a);
                placeCaretAtEnd(a);
              } else {
                editorEl.appendChild(a);
                placeCaretAtEnd(a);
              }
            }
          }
          onChanged();
        };
        if (typeof window.MiniPickLink === 'function') {
          window.MiniPickLink(selected).then(insertTarget);
          return;
        }
        const target = prompt('Enter URL (https://...) or [[Note Title]]:', 'https://');
        insertTarget(target);
        return;
      }
    }
    onChanged();
  }

  const api = { mdToHtml, htmlToMd, handleShortcutKey, applyCommand };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.MiniWysiwyg = api;
})(typeof window !== 'undefined' ? window : globalThis);
