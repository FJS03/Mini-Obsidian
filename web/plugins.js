/* Mini-Obsidian — Sandboxed Plugin Host.
   Each enabled plugin executes inside an isolated <iframe sandbox="allow-scripts">
   (opaque null origin, CSP default-src 'none') and communicates only via postMessage. */
(function (root) {
  'use strict';

  const LS_PLUGINS = 'mo.plugins';
  const sandboxes = new Map(); // id -> { iframe, info, commands: [{ id, label }] }
  let catalog = [];            // discovered manifests from /api/plugins
  let enabledSet = new Set();  // enabled plugin ids
  let hostApi = null;

  function loadEnabled() {
    try {
      const raw = localStorage.getItem(LS_PLUGINS);
      if (raw == null) return null; // null = first run (enable discovered plugins by default)
      return new Set(JSON.parse(raw));
    } catch (e) {
      return null;
    }
  }

  function saveEnabled() {
    try { localStorage.setItem(LS_PLUGINS, JSON.stringify([...enabledSet])); } catch (e) {}
  }

  function buildSrcdoc(pluginId) {
    return '<!DOCTYPE html><meta charset="utf-8">' +
      '<meta http-equiv="Content-Security-Policy" content="default-src \'none\'; script-src \'unsafe-inline\' \'unsafe-eval\';">' +
      '<script>(function(){' +
      '"use strict";' +
      'var pid=' + JSON.stringify(pluginId) + ';' +
      'var currentNote=null;' +
      'var cmds=Object.create(null);' +
      'var openHooks=[];' +
      'function post(kind,payload){window.parent.postMessage(Object.assign({__moPlugin:true,pluginId:pid,kind:kind},payload||{}),"*");}' +
      'var api={' +
        'getActiveNote:function(){return currentNote?Object.assign({},currentNote):null;},' +
        'registerCommand:function(c){if(!c||!c.id||typeof c.run!=="function")return;cmds[c.id]=c.run;post("registerCommand",{cmdId:String(c.id),label:String(c.label||c.id)});},' +
        'insertText:function(text){post("insertText",{text:String(text==null?"":text)});},' +
        'replaceContent:function(content){post("replaceContent",{content:String(content==null?"":content)});},' +
        'toast:function(message,kind){post("toast",{message:String(message==null?"":message),toastKind:kind||""});},' +
        'onNoteOpen:function(fn){if(typeof fn==="function")openHooks.push(fn);}' +
      '};' +
      'window.addEventListener("message",function(ev){' +
        'if(ev.source!==window.parent||!ev.data||ev.data.__moHost!==true)return;' +
        'var m=ev.data;' +
        'if("note" in m)currentNote=m.note;' +
        'try{' +
          'if(m.type==="load"){(new Function("api",m.code))(api);post("ready");}' +
          'else if(m.type==="run"&&cmds[m.cmdId]){cmds[m.cmdId](currentNote);}' +
          'else if(m.type==="noteOpen"){for(var i=0;i<openHooks.length;i++)openHooks[i](currentNote);}' +
        '}catch(err){post("error",{message:err&&err.message?err.message:String(err)});}' +
      '});' +
      '})();<\/script>';
  }

  window.addEventListener('message', (ev) => {
    const d = ev.data;
    if (!d || d.__moPlugin !== true) return;
    const box = sandboxes.get(d.pluginId);
    if (!box || ev.source !== box.iframe.contentWindow) return;

    if (d.kind === 'registerCommand') {
      box.commands.push({ id: d.cmdId, label: d.label });
    } else if (d.kind === 'toast' && hostApi) {
      hostApi.toast(d.message, d.toastKind);
    } else if (d.kind === 'insertText' && hostApi) {
      hostApi.insertText(d.text);
    } else if (d.kind === 'replaceContent' && hostApi) {
      hostApi.replaceContent(d.content);
    } else if (d.kind === 'error' && hostApi) {
      hostApi.toast('Plugin “' + box.info.name + '” error: ' + d.message, 'error');
    }
  });

  async function startPlugin(info) {
    stopPlugin(info.id);
    const res = await fetch('/api/plugins/' + encodeURIComponent(info.id) + '/code');
    if (!res.ok) throw new Error('Failed to load plugin ' + info.id);
    const code = await res.text();

    const iframe = document.createElement('iframe');
    iframe.setAttribute('sandbox', 'allow-scripts');
    iframe.hidden = true;
    iframe.setAttribute('aria-hidden', 'true');
    iframe.srcdoc = buildSrcdoc(info.id);

    const entry = { iframe, info, commands: [] };
    sandboxes.set(info.id, entry);

    await new Promise((resolve) => {
      iframe.addEventListener('load', () => {
        if (sandboxes.get(info.id) === entry && iframe.contentWindow) {
          iframe.contentWindow.postMessage({
            __moHost: true,
            type: 'load',
            code,
            note: hostApi ? hostApi.getActiveNote() : null,
          }, '*');
        }
        resolve();
      }, { once: true });
      document.body.appendChild(iframe);
    });
  }

  function stopPlugin(id) {
    const box = sandboxes.get(id);
    if (!box) return;
    box.iframe.remove();
    sandboxes.delete(id);
  }

  async function init(api) {
    hostApi = api;
    try {
      const res = await fetch('/api/plugins');
      catalog = res.ok ? await res.json() : [];
    } catch (e) {
      catalog = [];
    }
    const stored = loadEnabled();
    if (stored === null) {
      enabledSet = new Set(catalog.map((p) => p.id));
      if (catalog.length) saveEnabled();
    } else {
      enabledSet = stored;
    }

    for (const p of catalog) {
      if (enabledSet.has(p.id)) {
        try { await startPlugin(p); } catch (e) {
          if (hostApi) hostApi.toast('Could not load plugin “' + p.name + '”.', 'error');
        }
      }
    }
  }

  async function setEnabled(id, on) {
    const info = catalog.find((p) => p.id === id);
    if (!info) return false;
    if (on) {
      enabledSet.add(id);
      saveEnabled();
      await startPlugin(info);
    } else {
      enabledSet.delete(id);
      saveEnabled();
      stopPlugin(id);
    }
    return true;
  }

  function list() {
    return catalog.map((p) => ({ ...p, enabled: enabledSet.has(p.id) }));
  }

  function commands() {
    const out = [];
    for (const [pluginId, box] of sandboxes.entries()) {
      for (const c of box.commands) {
        out.push({
          pluginId,
          pluginName: box.info.name,
          id: pluginId + ':' + c.id,
          label: box.info.name + ': ' + c.label,
          run: () => {
            if (!box.iframe.contentWindow) return;
            box.iframe.contentWindow.postMessage({
              __moHost: true,
              type: 'run',
              cmdId: c.id,
              note: hostApi ? hostApi.getActiveNote() : null,
            }, '*');
          },
        });
      }
    }
    return out;
  }

  function notifyNoteOpen(note) {
    for (const box of sandboxes.values()) {
      if (box.iframe.contentWindow) {
        box.iframe.contentWindow.postMessage({ __moHost: true, type: 'noteOpen', note }, '*');
      }
    }
  }

  root.MiniPlugins = { init, list, setEnabled, commands, notifyNoteOpen };
})(typeof window !== 'undefined' ? window : globalThis);
