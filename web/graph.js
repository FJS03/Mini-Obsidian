/* Mini-Obsidian — canvas note graph.
   Real physics, spatial hash for repulsion, zoom/pan/pin.
   No dependencies. Reads its colours from the CSS tokens. */
(window.GraphEngine = (function () {
  'use strict';

  const TAU = Math.PI * 2;
  const CELL = 260;
  const REPULSE = 20000;
  const SPRING = 0.004;
  const DAMPING = 0.85;
  const CENTER_PULL = 0.0015;
  const MIN_DIST = 26;
  const MAX_V = 34;

  let cv = null, ctx = null, host = null;
  let nodes = [], edges = [], adj = new Map();
  let view = { x: 0, y: 0, k: 1 };
  let W = 0, H = 0, dpr = 1;
  let alpha = 1, raf = 0, running = false;
  let hovered = -1, filtered = '';
  let dragNode = -1, panning = false;
  let last = { x: 0, y: 0 };
  let onOpenCb = null;
  let palette = {};
  let reduced = false;

  // ---------------------------------------------------------------- colours

  function css(name, fallback) {
    const v = getComputedStyle(document.documentElement).getPropertyValue(name);
    return (v && v.trim()) || fallback;
  }

  function readPalette() {
    palette = {
      surface: css('--surface', '#0A1020'),
      raised: css('--raised', '#111A2E'),
      border: css('--border', '#1E2942'),
      borderStrong: css('--border-strong', '#2A3A5C'),
      accent: css('--accent', '#7AA2F7'),
      accentSoft: css('--accent-soft', '#A5B4FC'),
      text: css('--text', '#E5E7EB'),
      muted: css('--muted', '#767FA3'),
      faint: css('--faint', '#4A5375'),
      bg: css('--bg', '#050814'),
    };
  }

  function withAlpha(hex, a) {
    const h = hex.trim();
    if (h.startsWith('rgb')) return h.replace(/rgba?\(([^)]+)\)/, (m, inner) => {
      const p = inner.split(',').map((s) => s.trim());
      return 'rgba(' + p[0] + ',' + p[1] + ',' + p[2] + ',' + a + ')';
    });
    if (h.startsWith('#')) {
      const n = h.length === 4
        ? [parseInt(h[1] + h[1], 16), parseInt(h[2] + h[2], 16), parseInt(h[3] + h[3], 16)]
        : [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
      return 'rgba(' + n[0] + ',' + n[1] + ',' + n[2] + ',' + a + ')';
    }
    return h;
  }

  // ---------------------------------------------------------------- setup

  function resize() {
    if (!cv) return;
    const rect = cv.getBoundingClientRect();
    dpr = Math.min(window.devicePixelRatio || 1, 2);
    W = Math.max(320, Math.round(rect.width));
    H = Math.max(240, Math.round(rect.height));
    cv.width = Math.round(W * dpr);
    cv.height = Math.round(H * dpr);
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    draw();
  }

  function mount(canvas, rawNodes, rawEdges, opts) {
    unmount();
    cv = canvas;
    host = canvas.parentElement;
    ctx = cv.getContext('2d');
    onOpenCb = (opts && opts.onOpen) || function () {};
    reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
    readPalette();

    const deg = new Map();
    for (const e of rawEdges) {
      deg.set(e.from, (deg.get(e.from) || 0) + 1);
      deg.set(e.to, (deg.get(e.to) || 0) + 1);
    }

    const maxDeg = Math.max(1, ...[...deg.values()]);
    nodes = rawNodes.map((n, i) => {
      const d = deg.get(n.id) || 0;
      return {
        id: n.id,
        title: n.title || 'Untitled',
        deg: d,
        r: 7 + 9 * (d / maxDeg) + (d > 0 ? 2 : 0),
        x: 0, y: 0, vx: 0, vy: 0,
        pinned: false,
        i,
      };
    });

    const byId = new Map(nodes.map((n) => [n.id, n]));
    edges = rawEdges
      .map((e) => ({ a: byId.get(e.from), b: byId.get(e.to) }))
      .filter((e) => e.a && e.b);

    adj = new Map();
    for (const n of nodes) adj.set(n.id, new Set([n.id]));
    for (const e of edges) { adj.get(e.a.id).add(e.b.id); adj.get(e.b.id).add(e.a.id); }

    view = { x: 0, y: 0, k: 1 };
    hovered = -1;
    filtered = '';
    dragNode = -1;
    panning = false;

    resize();
    seed();
    setInteractions();
    if (reduced) { settle(400); alpha = 0; draw(); }
    else { alpha = 1; start(); }
  }

  function unmount() {
    stop();
    if (cv) {
      cv.removeEventListener('pointerdown', onPointerDown);
      cv.removeEventListener('pointermove', onPointerMove);
      cv.removeEventListener('pointerup', onPointerUp);
      cv.removeEventListener('pointerleave', onPointerUp);
      cv.removeEventListener('wheel', onWheel);
      cv.removeEventListener('dblclick', onDoubleClick);
    }
    nodes = []; edges = []; adj = new Map(); hovered = -1; dragNode = -1;
    cv = null; ctx = null; host = null;
  }

  function seed() {
    const cx = W / 2, cy = H / 2;
    const radius = Math.min(W, H) * 0.34;
    nodes.forEach((n, i) => {
      const a = (i / Math.max(1, nodes.length)) * TAU - Math.PI / 2;
      n.x = cx + radius * Math.cos(a);
      n.y = cy + radius * Math.sin(a);
      n.vx = 0; n.vy = 0;
    });
  }

  // ---------------------------------------------------------------- physics

  function step() {
    const cx = W / 2, cy = H / 2;

    // Spatial hash for repulsion.
    const buckets = new Map();
    const key = (gx, gy) => gx + ',' + gy;
    for (const n of nodes) {
      const gx = Math.floor(n.x / CELL), gy = Math.floor(n.y / CELL);
      const k = key(gx, gy);
      let arr = buckets.get(k);
      if (!arr) { arr = []; buckets.set(k, arr); }
      arr.push(n);
    }

    for (const n of nodes) { n.fx = 0; n.fy = 0; }

    for (const n of nodes) {
      const gx = Math.floor(n.x / CELL), gy = Math.floor(n.y / CELL);
      for (let ox = -1; ox <= 1; ox++) {
        for (let oy = -1; oy <= 1; oy++) {
          const arr = buckets.get(key(gx + ox, gy + oy));
          if (!arr) continue;
          for (const m of arr) {
            if (m.i <= n.i) continue;
            let dx = n.x - m.x, dy = n.y - m.y;
            let d = Math.sqrt(dx * dx + dy * dy);
            if (d < 0.01) { dx = (Math.random() - 0.5) * 2; dy = (Math.random() - 0.5) * 2; d = 1; }
            const dd = Math.max(d, MIN_DIST);
            const f = (REPULSE / (dd * dd)) * alpha;
            const ux = dx / d, uy = dy / d;
            n.fx += ux * f; n.fy += uy * f;
            m.fx -= ux * f; m.fy -= uy * f;
          }
        }
      }
    }

    for (const e of edges) {
      const { a, b } = e;
      const dx = b.x - a.x, dy = b.y - a.y;
      const d = Math.sqrt(dx * dx + dy * dy) || 1;
      const rest = 96 + (a.r + b.r) * 1.6;
      const f = (d - rest) * SPRING * alpha;
      const ux = dx / d, uy = dy / d;
      a.fx += ux * f; a.fy += uy * f;
      b.fx -= ux * f; b.fy -= uy * f;
    }

    for (const n of nodes) {
      n.fx += (cx - n.x) * CENTER_PULL * alpha;
      n.fy += (cy - n.y) * CENTER_PULL * alpha;

      if (n.pinned) { n.vx = 0; n.vy = 0; continue; }

      n.vx = (n.vx + n.fx) * DAMPING;
      n.vy = (n.vy + n.fy) * DAMPING;

      const sp = Math.sqrt(n.vx * n.vx + n.vy * n.vy);
      if (sp > MAX_V) { n.vx = (n.vx / sp) * MAX_V; n.vy = (n.vy / sp) * MAX_V; }

      n.x += n.vx;
      n.y += n.vy;
    }

    alpha *= 0.985;
    if (alpha < 0.006) alpha = 0;
  }

  function settle(steps) {
    for (let i = 0; i < steps; i++) { alpha = Math.max(alpha, 0.35); step(); }
    alpha = 0;
    fit();
  }

  function fit() {
    if (!nodes.length) return;
    let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
    for (const n of nodes) {
      minX = Math.min(minX, n.x - n.r); minY = Math.min(minY, n.y - n.r);
      maxX = Math.max(maxX, n.x + n.r); maxY = Math.max(maxY, n.y + n.r);
    }
    const pad = 60;
    const bw = Math.max(1, maxX - minX + pad * 2);
    const bh = Math.max(1, maxY - minY + pad * 2);
    const k = Math.min(W / bw, H / bh, 1.6);
    view.k = k;
    view.x = W / 2 - ((minX + maxX) / 2) * k;
    view.y = H / 2 - ((minY + maxY) / 2) * k;
  }

  function start() {
    if (raf) return;
    running = true;
    const loop = () => {
      if (!cv) { running = false; raf = 0; return; }
      if (alpha > 0) step();
      draw();
      if (alpha > 0 || dragNode >= 0 || panning) {
        raf = requestAnimationFrame(loop);
      } else {
        running = false; raf = 0;
      }
    };
    raf = requestAnimationFrame(loop);
  }

  function stop() {
    if (raf) cancelAnimationFrame(raf);
    raf = 0; running = false;
    alpha = 0;
  }

  function wake(minAlpha) {
    if (reduced) { draw(); return; }
    alpha = Math.max(alpha, minAlpha == null ? 0.34 : minAlpha);
    start();
  }

  // ---------------------------------------------------------------- drawing

  function draw() {
    if (!ctx) return;
    ctx.clearRect(0, 0, W, H);
    if (!nodes.length) {
      ctx.fillStyle = palette.muted;
      ctx.font = '13px ' + css('--ui', 'sans-serif');
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText('No links yet. Write [[Another note]] to connect notes.', W / 2, H / 2);
      return;
    }

    const k = view.k, ox = view.x, oy = view.y;
    const sx = (n) => n.x * k + ox;
    const sy = (n) => n.y * k + oy;

    const hoverSet = hovered >= 0 ? (adj.get(nodes[hovered].id) || new Set()) : null;
    const q = filtered.toLowerCase();

    // edges
    for (const e of edges) {
      const a = e.a, b = e.b;
      const ax = sx(a), ay = sy(a), bx = sx(b), by = sy(b);
      if (Math.max(ax, bx) < -40 || Math.min(ax, bx) > W + 40) continue;
      if (Math.max(ay, by) < -40 || Math.min(ay, by) > H + 40) continue;

      const near = hoverSet && (a.id === nodes[hovered].id || b.id === nodes[hovered].id);
      let alphaE = 0.55;
      if (hoverSet) alphaE = near ? 0.95 : 0.08;

      // slight curve so parallel links stay distinguishable
      const mx = (ax + bx) / 2 + (by - ay) * 0.06;
      const my = (ay + by) / 2 - (bx - ax) * 0.06;

      ctx.beginPath();
      ctx.moveTo(ax, ay);
      ctx.quadraticCurveTo(mx, my, bx, by);
      ctx.strokeStyle = near ? palette.accent : withAlpha(palette.borderStrong, alphaE);
      ctx.lineWidth = near ? 2 : 1.1;
      ctx.stroke();
    }

    // nodes
    for (const n of nodes) {
      const x = sx(n), y = sy(n);
      const r = Math.max(3, n.r * k);
      if (x < -r - 30 || x > W + r + 30 || y < -r - 30 || y > H + r + 30) continue;

      const isHover = hovered === n.i;
      const inHover = !hoverSet || hoverSet.has(n.id);
      const qMatch = !q || n.title.toLowerCase().includes(q);
      const nodeAlpha = qMatch ? (inHover ? 1 : 0.16) : 0.10;

      // halo
      if (isHover || (q && qMatch)) {
        const g = ctx.createRadialGradient(x, y, r * 0.6, x, y, r * 2.6);
        g.addColorStop(0, withAlpha(palette.accent, 0.30));
        g.addColorStop(1, withAlpha(palette.accent, 0));
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(x, y, r * 2.6, 0, TAU);
        ctx.fill();
      }

      ctx.beginPath();
      ctx.arc(x, y, r, 0, TAU);
      const grad = ctx.createRadialGradient(x - r * 0.3, y - r * 0.35, r * 0.2, x, y, r);
      grad.addColorStop(0, withAlpha(palette.accent, 0.30 * nodeAlpha + 0.06));
      grad.addColorStop(1, withAlpha(palette.raised, 0.95 * nodeAlpha + 0.05));
      ctx.fillStyle = grad;
      ctx.fill();

      ctx.lineWidth = isHover ? 2.6 : 1.5;
      ctx.strokeStyle = withAlpha(palette.accent, 0.55 + 0.45 * nodeAlpha);
      ctx.stroke();

      // pinned ring
      if (n.pinned) {
        ctx.beginPath();
        ctx.arc(x, y, r + 4, 0, TAU);
        ctx.strokeStyle = withAlpha(palette.accentSoft, 0.6);
        ctx.lineWidth = 1;
        ctx.setLineDash([2, 3]);
        ctx.stroke();
        ctx.setLineDash([]);
      }

      // label
      const showLabel = isHover || (q && qMatch) || k >= 1.15 || n.r > 13 || nodes.length <= 14;
      if (showLabel) {
        ctx.font = (isHover ? '600 ' : '500 ') + Math.min(13, Math.max(10, 11 * Math.min(k, 1.4))) + 'px ' + css('--ui', 'sans-serif');
        ctx.textAlign = 'center';
        ctx.textBaseline = 'top';
        const label = n.title.length > 26 ? n.title.slice(0, 25) + '…' : n.title;
        const ly = y + r + 6;
        ctx.lineWidth = 3;
        ctx.strokeStyle = palette.surface;
        ctx.strokeText(label, x, ly);
        ctx.fillStyle = inHover ? palette.text : withAlpha(palette.text, 0.5);
        ctx.fillText(label, x, ly);
      }
    }
  }

  // ---------------------------------------------------------------- hit testing

  function nodeAt(clientX, clientY) {
    const rect = cv.getBoundingClientRect();
    const px = clientX - rect.left, py = clientY - rect.top;
    for (let i = nodes.length - 1; i >= 0; i--) {
      const n = nodes[i];
      const x = n.x * view.k + view.x;
      const y = n.y * view.k + view.y;
      const r = Math.max(6, n.r * view.k) + 4;
      const dx = px - x, dy = py - y;
      if (dx * dx + dy * dy <= r * r) return n;
    }
    return null;
  }

  function toWorld(clientX, clientY) {
    const rect = cv.getBoundingClientRect();
    return {
      x: (clientX - rect.left - view.x) / view.k,
      y: (clientY - rect.top - view.y) / view.k,
    };
  }

  // ---------------------------------------------------------------- events

  function onPointerDown(e) {
    if (e.button !== 0) return;
    const hit = nodeAt(e.clientX, e.clientY);
    if (hit) {
      dragNode = hit.i;
      hit.pinned = true;
      const w = toWorld(e.clientX, e.clientY);
      hit.x = w.x; hit.y = w.y; hit.vx = 0; hit.vy = 0;
      cv.setPointerCapture(e.pointerId);
      wake(0.2);
    } else {
      panning = true;
      cv.classList.add('is-panning');
      last = { x: e.clientX, y: e.clientY };
      cv.setPointerCapture(e.pointerId);
    }
  }

  function onPointerMove(e) {
    if (dragNode >= 0) {
      const w = toWorld(e.clientX, e.clientY);
      const n = nodes[dragNode];
      n.x = w.x; n.y = w.y; n.vx = 0; n.vy = 0;
      wake(0.2);
      return;
    }
    if (panning) {
      view.x += e.clientX - last.x;
      view.y += e.clientY - last.y;
      last = { x: e.clientX, y: e.clientY };
      draw();
      return;
    }
    const hit = nodeAt(e.clientX, e.clientY);
    const next = hit ? hit.i : -1;
    cv.style.cursor = hit ? 'pointer' : 'grab';
    if (next !== hovered) {
      hovered = next;
      draw();
    } else if (hit) {
      draw();
    }
  }

  function onPointerUp() {
    if (dragNode >= 0) {
      const n = nodes[dragNode];
      if (n) n.pinned = true;
      dragNode = -1;
      wake(0.3);
    }
    panning = false;
    if (cv) cv.classList.remove('is-panning');
  }

  function onWheel(e) {
    e.preventDefault();
    const rect = cv.getBoundingClientRect();
    const px = e.clientX - rect.left, py = e.clientY - rect.top;
    const factor = e.deltaY < 0 ? 1.12 : 1 / 1.12;
    const k = Math.min(4, Math.max(0.25, view.k * factor));
    view.x = px - (px - view.x) * (k / view.k);
    view.y = py - (py - view.y) * (k / view.k);
    view.k = k;
    draw();
  }

  function onDoubleClick(e) {
    const hit = nodeAt(e.clientX, e.clientY);
    if (hit && onOpenCb) onOpenCb(hit.id);
  }

  function setInteractions() {
    cv.addEventListener('pointerdown', onPointerDown);
    cv.addEventListener('pointermove', onPointerMove);
    cv.addEventListener('pointerup', onPointerUp);
    cv.addEventListener('pointerleave', onPointerUp);
    cv.addEventListener('wheel', onWheel, { passive: false });
    cv.addEventListener('dblclick', onDoubleClick);
  }

  // ---------------------------------------------------------------- public

  return {
    mount,
    unmount,
    relayout() {
      if (!cv) return;
      for (const n of nodes) n.pinned = false;
      seed();
      view = { x: 0, y: 0, k: 1 };
      if (reduced) { settle(400); draw(); } else { alpha = 1; start(); }
    },
    recolor() {
      readPalette();
      draw();
    },
    filter(q) {
      filtered = (q || '').trim();
      draw();
    },
    resize: () => resize(),
  };
})());
