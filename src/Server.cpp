#include "../include/Server.h"
#include "../include/NoteStore.h"
#include "../include/PreviewEngine.h"
#include "../include/PdfExport.h"
#include "../include/SimpleJson.h"
#include <httplib.h>
#include <iostream>
#include <string>
#include <filesystem>
#include <sstream>
#include <fstream>

namespace fs = std::filesystem;

static std::string htmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            default:   out += c;
        }
    }
    return out;
}

static std::string getIndexHtml() {
    return R"MINIOBSIDIAN(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Mini-Obsidian</title>
<link rel="icon" type="image/svg+xml" href="/icon.svg">
<style>
:root{
  --bg:#050814;
  --surface:#0A0A0A;
  --editor:#000000;
  --input:#1E1E21;
  --border:#34343E;
  --text:#E5E7EB;
  --muted:#5D597A;
}
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;background:var(--bg);color:var(--text);height:100vh;display:flex;flex-direction:column}
header{background:#34343E;padding:10px 16px;display:flex;align-items:center;gap:12px;border-bottom:1px solid var(--border)}
header h1{font-size:16px;color:var(--text)}
header .spacer{flex:1}
header button{background:var(--input);color:var(--text);border:1px solid var(--border);padding:6px 12px;border-radius:4px;cursor:pointer;font-size:13px}
button{background:var(--input);color:var(--text);border:1px solid var(--border);padding:6px 12px;border-radius:4px;cursor:pointer;font-size:13px}
button:hover{background:var(--border);color:var(--text)}
button.primary{background:var(--muted);border-color:var(--text);color:var(--text);font-weight:600}
button.danger{background:var(--input);border-color:var(--muted);color:var(--text)}
input,textarea{background:var(--input);color:var(--text);border:1px solid var(--border);border-radius:4px;padding:8px;font-size:14px;font-family:inherit}
input:focus,textarea:focus{outline:none;border-color:var(--text)}
.main{display:flex;flex:1;overflow:hidden}
.sidebar{width:260px;background:var(--surface);border-right:1px solid var(--border);display:flex;flex-direction:column}
.sidebar .search{padding:10px}
.sidebar .search input{width:100%}
.sidebar .newbtn{margin:0 10px 10px}
.sidebar ul{list-style:none;overflow-y:auto;flex:1}
.sidebar li{padding:10px 14px;cursor:pointer;border-bottom:1px solid var(--border);font-size:14px;color:var(--text)}
.sidebar li:hover{background:var(--border)}
.sidebar li.active{background:var(--border);border-left:3px solid var(--text)}
.sidebar li:focus{outline:2px solid var(--text);outline-offset:-2px}
.sidebar li.empty{cursor:default;color:var(--muted);font-style:italic}
.content{flex:1;display:flex;flex-direction:column;overflow:hidden}
.toolbar{padding:10px 16px;display:flex;gap:8px;border-bottom:1px solid var(--border);align-items:center}
.toolbar input.title{flex:1;font-size:16px;font-weight:600;color:var(--text)}
.editor{flex:1;display:flex;overflow:hidden}
.editor textarea{flex:1;resize:none;border:none;padding:16px;font-family:'Consolas','Courier New',monospace;font-size:14px;line-height:1.5;background:var(--editor);color:var(--text)}
.preview{flex:1;padding:16px;overflow-y:auto;border-left:1px solid var(--border);background:var(--editor);color:var(--text)}
.preview h1,.preview h2,.preview h3{color:var(--text);border-bottom:1px solid var(--border);padding-bottom:6px;margin:12px 0 6px}
.preview p{margin:8px 0;line-height:1.6;color:var(--text)}
.preview ul{padding-left:24px;margin:8px 0}
.preview li{margin:4px 0;color:var(--text)}
.preview strong{color:var(--text);font-weight:700}
.preview em{color:var(--muted);font-style:italic}
.status{padding:6px 16px;font-size:12px;color:var(--muted);border-top:1px solid var(--border)}
.wikilink{color:#7aa2f7;text-decoration:underline;cursor:pointer}
.wikilink:hover{color:#a5b4fc}
.wikilink-unresolved{color:#5D597A;opacity:0.6}
#backlinks{padding:8px 16px;border-top:1px solid var(--border);font-size:13px;color:var(--muted);max-height:120px;overflow-y:auto}
#backlinks a{color:var(--text);text-decoration:underline;cursor:pointer;margin-right:8px}
#backlinks .bl-head{font-size:12px;color:var(--muted);margin-bottom:4px}
#graphOverlay{position:fixed;inset:0;background:rgba(5,8,20,0.95);display:none;align-items:center;justify-content:center;z-index:9999;padding:10px;flex-direction:column}
#graphOverlay .graph-header{width:100%;max-width:90vw;display:flex;justify-content:space-between;align-items:center;margin-bottom:8px}
#graphOverlay .graph-title{color:#E5E7EB;font-size:16px;font-weight:700}
#graphOverlay .graph-stats{color:#94A3B8;font-size:12px}
#graphOverlay svg{background:#0F172A;border:2px solid #7aa2f7;border-radius:12px;max-width:90vw;max-height:80vh;cursor:grab;box-shadow:0 0 40px rgba(122,162,247,0.15)}
#graphOverlay svg:active{cursor:grabbing}
#graphClose{background:#1e293b;color:#E5E7EB;border:1px solid #7aa2f7;padding:8px 16px;border-radius:6px;cursor:pointer;font-size:13px;font-weight:600}
#graphClose:hover{background:#7aa2f7;color:#0F172A}
#graphHint{color:#64748B;font-size:11px;margin-top:6px;text-align:center}
#graphClose{position:absolute;top:20px;right:24px;background:var(--input);color:var(--text);border:1px solid var(--border);padding:6px 12px;cursor:pointer;z-index:60}
</style>
)MINIOBSIDIAN" R"MINIOBSIDIAN(</head>
<body>
<header><h1>Mini-Obsidian</h1><span class="spacer"></span><button onclick="showGraph()">Graph</button><button onclick="exportCurrent()">Export PDF</button></header>
<div class="main">
  <aside class="sidebar">
    <div class="search"><input id="search" placeholder="Search notes..." oninput="onSearch()"></div>
    <button class="newbtn" onclick="newNote()">+ New Note</button>
    <ul id="notelist"></ul>
  </aside>
  <section class="content">
    <div class="toolbar">
      <input class="title" id="title" placeholder="Note title" oninput="onEdit()">
      <button class="primary" onclick="saveNote()">Save</button>
      <button class="danger" onclick="deleteNote()">Delete</button>
    </div>
    <div class="editor">
      <textarea id="content" placeholder="Write markdown here..." oninput="onEdit()"></textarea>
      <div class="preview" id="preview"></div>
      <div id="backlinks"></div>
    </div>
    <div class="status" id="status">Ready</div>
  </section>
</div>
<div id="graphOverlay">
  <div class="graph-header">
    <span class="graph-title">Note Graph</span>
    <span class="graph-stats" id="graphStats"></span>
    <button id="graphClose" onclick="hideGraph()">Close</button>
  </div>
  <svg id="graphSvg" width="800" height="550"></svg>
  <div id="graphHint">Drag nodes to rearrange. Click a node to open the note.</div>
</div>
<script>
let currentId=null;
let allNotes=[];
let previewTimer=null;
let dirty=false;
async function loadNotes(){
  const r=await fetch('/api/notes');
  allNotes=await r.json();
  renderList(allNotes);
}
function renderList(notes){
  const ul=document.getElementById('notelist');
  ul.innerHTML='';
  if(notes.length===0){
    const li=document.createElement('li');
    li.className='empty';
    li.textContent=document.getElementById('search').value.trim()?'No matches':'No notes yet - click + New Note';
    ul.appendChild(li);
    return;
  }
  notes.forEach(n=>{
    const li=document.createElement('li');
    li.textContent=n.title;
    li.dataset.id=n.id;
    if(n.id===currentId) li.classList.add('active');
    li.onclick=()=>openNote(n.id);
    li.tabIndex=0;
    li.setAttribute('role','button');
    li.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();openNote(n.id);}};
    ul.appendChild(li);
  });
}
async function onSearch(){
  const q=document.getElementById('search').value.trim();
  if(!q){renderList(allNotes);return;}
  const r=await fetch('/api/search?q='+encodeURIComponent(q));
  const res=await r.json();
  renderList(res);
}
function onEdit(){
  dirty=true;
  setStatus('Unsaved changes');
  clearTimeout(previewTimer);
  previewTimer=setTimeout(updatePreview,250);
}
async function updatePreview(){
  const r=await fetch('/api/preview',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({content:document.getElementById('content').value})});
  document.getElementById('preview').innerHTML=await r.text();
}
async function openNote(id){
  if(dirty && !confirm('Discard unsaved changes?'))return;
  dirty=false;
  currentId=id;
  const r=await fetch('/api/notes/'+id);
  const n=await r.json();
  document.getElementById('title').value=n.title;
  document.getElementById('content').value=n.content;
  const pr=await fetch('/api/preview/'+id);
  document.getElementById('preview').innerHTML=await pr.text();
  document.querySelectorAll('#notelist li').forEach(li=>li.classList.toggle('active', +li.dataset.id===id));
  loadBacklinks(id);
  setStatus('Opened: '+n.title);
}
function newNote(){
  if(dirty && !confirm('Discard unsaved changes?'))return;
  dirty=false;
  currentId=null;
  document.getElementById('title').value='';
  document.getElementById('content').value='';
  document.getElementById('preview').innerHTML='';
  document.querySelectorAll('#notelist li').forEach(li=>li.classList.remove('active'));
  setStatus('New note');
}
async function saveNote(){
  const title=document.getElementById('title').value.trim();
  const content=document.getElementById('content').value;
  if(!title){setStatus('Title required');return;}
  if(currentId===null){
    const r=await fetch('/api/notes',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({title,content})});
    const d=await r.json();
    if(!d.id||d.id<1){setStatus('Save failed');return;}
    currentId=d.id;
  } else {
    await fetch('/api/notes/'+currentId,{method:'PUT',headers:{'Content-Type':'application/json'},body:JSON.stringify({title,content})});
  }
  await loadNotes();
  const pr=await fetch('/api/preview/'+currentId);
  document.getElementById('preview').innerHTML=await pr.text();
  dirty=false;
  setStatus('Saved');
}
async function deleteNote(){
  if(currentId===null){setStatus('Nothing to delete');return;}
  if(!confirm('Delete this note?'))return;
  dirty=false;
  await fetch('/api/notes/'+currentId,{method:'DELETE'});
  newNote();
  await loadNotes();
  setStatus('Deleted');
}
async function exportCurrent(){
  if(currentId===null){setStatus('Save first');return;}
  const r=await fetch('/api/export/'+currentId);
  const d=await r.json();
  if(d.file){
    const a=document.createElement('a');
    a.href='/download/'+encodeURIComponent(d.file);
    a.download=d.file;
    a.click();
    setStatus('Exported '+d.file);
  } else {
    setStatus('Export failed');
  }
}
function setStatus(t){document.getElementById('status').textContent=t;}
// Intercept clicks on wikilinks to load the target note in-place.
document.body.addEventListener('click',e=>{
  const link=e.target.closest('.wikilink');
  if(link){
    e.preventDefault();
    openNote(parseInt(link.dataset.id,10));
  }
});
async function loadBacklinks(id){
  const container=document.getElementById('backlinks');
  container.innerHTML='';
  try{
    const r=await fetch('/api/notes/'+id+'/backlinks');
    const res=await r.json();
    if(res.length===0){
      container.innerHTML='<div class="bl-head">No backlinks yet.</div>';
      return;
    }
    const h=document.createElement('div');
    h.className='bl-head';
    h.textContent='Linked from:';
    container.appendChild(h);
    res.forEach(n=>{
      const a=document.createElement('a');
      a.href='#'; a.textContent=n.title;
      a.onclick=e=>{e.preventDefault();openNote(n.id);};
      container.appendChild(a);
    });
  }catch(err){
    container.innerHTML='';
  }
}
async function showGraph(){
  const overlay=document.getElementById('graphOverlay');
  overlay.style.display='flex';
  try{
    const r=await fetch('/api/graph');
    const g=await r.json();
    const nodes=g.nodes||[], edges=g.edges||[];
    document.getElementById('graphStats').textContent=nodes.length+' notes, '+edges.length+' links';
    renderGraph(nodes, edges);
  }catch(err){
    overlay.style.display='none';
  }
}
function hideGraph(){document.getElementById('graphOverlay').style.display='none';}
function renderGraph(nodes,edges){
  const svg=document.getElementById('graphSvg');
  svg.innerHTML='';
  const w=800, h=550;
  svg.setAttribute('width',w); svg.setAttribute('height',h);
  const cx=w/2, cy=h/2, r=Math.min(w,h)*0.38;
  const pos={};
  const degree={};
  nodes.forEach(n=>degree[n.id]=0);
  edges.forEach(e=>{ degree[e.from]=(degree[e.from]||0)+1; degree[e.to]=(degree[e.to]||0)+1; });
  nodes.forEach((n,i)=>{
    const a=(i/nodes.length)*2*Math.PI;
    pos[n.id]={x:cx+r*Math.cos(a), y:cy+r*Math.sin(a)};
  });
  for(let it=0; it<80; it++){
    nodes.forEach((n1,i)=>{
      nodes.forEach((n2,j)=>{
        if(i>=j) return;
        const dx=pos[n1.id].x-pos[n2.id].x;
        const dy=pos[n1.id].y-pos[n2.id].y;
        const d=Math.sqrt(dx*dx+dy*dy)||1;
        const f=600/(d*d);
        pos[n1.id].x+=dx/d*f; pos[n1.id].y+=dy/d*f;
        pos[n2.id].x-=dx/d*f; pos[n2.id].y-=dy/d*f;
      });
    });
    edges.forEach(e=>{
      const f=pos[e.from], t=pos[e.to];
      if(!f||!t) return;
      const dx=t.x-f.x, dy=t.y-f.y;
      const d=Math.sqrt(dx*dx+dy*dy)||1;
      const frc=(d-100)*0.015;
      f.x+=dx/d*frc; f.y+=dy/d*frc;
      t.x-=dx/d*frc; t.y-=dy/d*frc;
    });
    nodes.forEach(n=>{
      pos[n.id].x+=(cx-pos[n.id].x)*0.005;
      pos[n.id].y+=(cy-pos[n.id].y)*0.005;
      pos[n.id].x=Math.max(24,Math.min(w-24,pos[n.id].x));
      pos[n.id].y=Math.max(24,Math.min(h-24,pos[n.id].y));
    });
  }
  // SVG defs.
  const defs=document.createElementNS('http://www.w3.org/2000/svg','defs');
  const grad=document.createElementNS('http://www.w3.org/2000/svg','radialGradient');
  grad.setAttribute('id','nodeGrad');
  const s1=document.createElementNS('http://www.w3.org/2000/svg','stop'); s1.setAttribute('offset','0%'); s1.setAttribute('stop-color','#334155');
  const s2=document.createElementNS('http://www.w3.org/2000/svg','stop'); s2.setAttribute('offset','100%'); s2.setAttribute('stop-color','#1e293b');
  grad.appendChild(s1); grad.appendChild(s2); defs.appendChild(grad);
  const filt=document.createElementNS('http://www.w3.org/2000/svg','filter'); filt.setAttribute('id','glow');
  const fe=document.createElementNS('http://www.w3.org/2000/svg','feGaussianBlur'); fe.setAttribute('stdDeviation','3'); fe.setAttribute('result','blur'); filt.appendChild(fe);
  const merge=document.createElementNS('http://www.w3.org/2000/svg','feMerge');
  const m1=document.createElementNS('http://www.w3.org/2000/svg','feMergeNode'); m1.setAttribute('in','blur');
  const m2=document.createElementNS('http://www.w3.org/2000/svg','feMergeNode'); m2.setAttribute('in','SourceGraphic');
  merge.appendChild(m1); merge.appendChild(m2); filt.appendChild(merge); defs.appendChild(filt);
  svg.appendChild(defs);
  // Edges.
  const edgeGroup=document.createElementNS('http://www.w3.org/2000/svg','g');
  edges.forEach(e=>{
    const f=pos[e.from], t=pos[e.to];
    if(!f||!t) return;
    const line=document.createElementNS('http://www.w3.org/2000/svg','line');
    line.setAttribute('x1',f.x); line.setAttribute('y1',f.y);
    line.setAttribute('x2',t.x); line.setAttribute('y2',t.y);
    line.setAttribute('stroke','#7aa2f7'); line.setAttribute('stroke-width','2');
    line.setAttribute('stroke-opacity','0.5'); line.setAttribute('stroke-linecap','round');
    edgeGroup.appendChild(line);
  });
  svg.appendChild(edgeGroup);
  // Nodes.
  const nodeGroup=document.createElementNS('http://www.w3.org/2000/svg','g');
  nodes.forEach(n=>{
    const p=pos[n.id];
    const d=degree[n.id]||0;
    const radius=14+Math.min(d,5)*2;
    const glow=document.createElementNS('http://www.w3.org/2000/svg','circle');
    glow.setAttribute('cx',p.x); glow.setAttribute('cy',p.y); glow.setAttribute('r',radius+4);
    glow.setAttribute('fill','#7aa2f7'); glow.setAttribute('opacity','0.12');
    nodeGroup.appendChild(glow);
    const circle=document.createElementNS('http://www.w3.org/2000/svg','circle');
    circle.setAttribute('cx',p.x); circle.setAttribute('cy',p.y); circle.setAttribute('r',radius);
    circle.setAttribute('fill','url(#nodeGrad)'); circle.setAttribute('stroke','#7aa2f7'); circle.setAttribute('stroke-width','2');
    circle.style.cursor='pointer';
    circle.onmouseover=()=>{ circle.setAttribute('stroke-width','3'); };
    circle.onmouseout=()=>{ circle.setAttribute('stroke-width','2'); };
    circle.onclick=()=>{hideGraph();openNote(n.id);};
    nodeGroup.appendChild(circle);
    const text=document.createElementNS('http://www.w3.org/2000/svg','text');
    text.setAttribute('x',p.x); text.setAttribute('y',p.y+4);
    text.setAttribute('text-anchor','middle'); text.setAttribute('fill','#E5E7EB'); text.setAttribute('font-size','10'); text.setAttribute('font-weight','600');
    text.textContent=(n.title.length>12)?n.title.slice(0,12)+'...':n.title;
    nodeGroup.appendChild(text);
    // Tooltip.
    const tip=document.createElementNS('http://www.w3.org/2000/svg','g'); tip.style.display='none';
    const tipRect=document.createElementNS('http://www.w3.org/2000/svg','rect');
    tipRect.setAttribute('x',p.x-60); tipRect.setAttribute('y',p.y-radius-24);
    tipRect.setAttribute('width','120'); tipRect.setAttribute('height','16'); tipRect.setAttribute('rx','4');
    tipRect.setAttribute('fill','#0F172A'); tipRect.setAttribute('stroke','#7aa2f7');
    tip.appendChild(tipRect);
    const tipText=document.createElementNS('http://www.w3.org/2000/svg','text');
    tipText.setAttribute('x',p.x); tipText.setAttribute('y',p.y-radius-12);
    tipText.setAttribute('text-anchor','middle'); tipText.setAttribute('fill','#E5E7EB'); tipText.setAttribute('font-size','11');
    tipText.textContent=n.title;
    tip.appendChild(tipText);
    nodeGroup.appendChild(tip);
    circle.onmouseenter=()=>{ tip.style.display='block'; };
    circle.onmouseleave=()=>{ tip.style.display='none'; };
  });
  svg.appendChild(nodeGroup);
}
document.addEventListener('keydown',e=>{
  if((e.ctrlKey||e.metaKey)&&e.key.toLowerCase()==='s'){e.preventDefault();saveNote();}
});
window.addEventListener('beforeunload',e=>{if(dirty){e.preventDefault();e.returnValue='';}});
loadNotes();
</script>
</body>
</html>)MINIOBSIDIAN";
}

void Server::run(int port) {
    httplib::Server svr;

    svr.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("{\"status\":\"ok\"}", "application/json");
    });

    svr.Get("/api/notes", [](const httplib::Request&, httplib::Response& res) {
        auto notes = NoteStore::listAllNotes();
        std::string json = "[";
        for (size_t i = 0; i < notes.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(notes[i].id) +
                    ",\"title\":\"" + jsonEscape(notes[i].title) + "\"" +
                    ",\"createdAt\":\"" + jsonEscape(notes[i].createdAt) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        std::string json = "{\"id\":" + std::to_string(n.id) +
            ",\"title\":\"" + jsonEscape(n.title) + "\"" +
            ",\"content\":\"" + jsonEscape(n.content) + "\"" +
            ",\"filePath\":\"" + jsonEscape(n.filePath) + "\"" +
            ",\"createdAt\":\"" + jsonEscape(n.createdAt) + "\"}";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/preview/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("not found", "text/plain"); return; }
        auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
            int tid = NoteStore::getNoteIdByTitle(title);
            if (tid < 1) return "";
            return "<a class=\"wikilink\" data-id=\"" + std::to_string(tid) + "\">" + htmlEscape(alias) + "</a>";
        };
        res.set_content(PreviewEngine::markdownToHtml(n.content, renderer), "text/html");
    });

    svr.Post("/api/preview", [](const httplib::Request& req, httplib::Response& res) {
        std::string content;
        jsonStringField(req.body, "content", content);
        auto renderer = [](const std::string& title, const std::string& alias) -> std::string {
            int tid = NoteStore::getNoteIdByTitle(title);
            if (tid < 1) return "";
            return "<a class=\"wikilink\" data-id=\"" + std::to_string(tid) + "\">" + htmlEscape(alias) + "</a>";
        };
        res.set_content(PreviewEngine::markdownToHtml(content, renderer), "text/html");
    });

    svr.Post("/api/notes", [](const httplib::Request& req, httplib::Response& res) {
        std::string title, content;
        jsonStringField(req.body, "title", title);
        jsonStringField(req.body, "content", content);
        if (title.empty()) { res.status = 400; res.set_content("{\"error\":\"title required\"}", "application/json"); return; }
        int id = NoteStore::createNote(title, content);
        if (id <= 0) { res.status = 500; res.set_content("{\"error\":\"could not save note\"}", "application/json"); return; }
        res.set_content("{\"id\":" + std::to_string(id) + "}", "application/json");
    });

    svr.Put(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        std::string title, content;
        bool hasTitle = jsonStringField(req.body, "title", title);
        bool hasContent = jsonStringField(req.body, "content", content);
        Note cur = NoteStore::getNote(id);
        if (cur.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        // Empty content is a real edit (user cleared the note), so only fall back when the field is missing.
        if (!hasTitle || title.empty()) title = cur.title;
        if (!hasContent) content = cur.content;
        if (NoteStore::updateNote(id, title, content)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 400;
            res.set_content("{\"error\":\"update failed\"}", "application/json");
        }
    });

    svr.Delete(R"(/api/notes/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        if (NoteStore::deleteNote(id)) {
            res.set_content("{\"ok\":true}", "application/json");
        } else {
            res.status = 404;
            res.set_content("{\"error\":\"not found\"}", "application/json");
        }
    });

    svr.Get("/api/search", [](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.get_param_value("q");
        auto results = NoteStore::searchNotes(q);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Notes this note links to (outgoing).
    svr.Get(R"(/api/notes/(\d+)/links)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        auto results = NoteStore::getLinksFrom(id);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Notes that link to this note (backlinks).
    svr.Get(R"(/api/notes/(\d+)/backlinks)", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        auto results = NoteStore::getLinksTo(id);
        std::string json = "[";
        for (size_t i = 0; i < results.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(results[i].id) +
                    ",\"title\":\"" + jsonEscape(results[i].title) + "\"}";
        }
        json += "]";
        res.set_content(json, "application/json");
    });

    // Full graph (nodes + edges) for the graph view.
    svr.Get("/api/graph", [](const httplib::Request&, httplib::Response& res) {
        auto notes = NoteStore::listAllNotes();
        auto links = NoteStore::getAllLinks();
        std::string json = "{\"nodes\":[";
        for (size_t i = 0; i < notes.size(); ++i) {
            if (i) json += ",";
            json += "{\"id\":" + std::to_string(notes[i].id) +
                    ",\"title\":\"" + jsonEscape(notes[i].title) + "\"}";
        }
        json += "],\"edges\":[";
        for (size_t i = 0; i < links.size(); ++i) {
            if (i) json += ",";
            json += "{\"from\":" + std::to_string(links[i].first) +
                    ",\"to\":" + std::to_string(links[i].second) + "}";
        }
        json += "]}";
        res.set_content(json, "application/json");
    });

    svr.Get(R"(/api/export/(\d+))", [](const httplib::Request& req, httplib::Response& res) {
        int id = std::stoi(req.matches[1].str());
        Note n = NoteStore::getNote(id);
        if (n.id == -1) { res.status = 404; res.set_content("{\"error\":\"not found\"}", "application/json"); return; }
        std::string pdfName = n.title;
        for (char& c : pdfName) {
            if ((unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos) c = '_';
        }
        if (pdfName.empty()) pdfName = "note";
        std::string pdfFilename = pdfName + ".pdf";
        if (PdfExport::exportNoteToPdf(n.title, n.content, pdfFilename)) {
            res.set_content("{\"ok\":true,\"file\":\"" + jsonEscape(pdfFilename) + "\"}", "application/json");
        } else {
            res.status = 500;
            res.set_content("{\"error\":\"export failed\"}", "application/json");
        }
    });

    svr.Get(R"(/download/(.+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string name = req.matches[1].str();
        if (name.find("..") != std::string::npos || name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
            res.status = 400; res.set_content("bad filename", "text/plain"); return;
        }
        if (!fs::exists(name)) { res.status = 404; res.set_content("not found", "text/plain"); return; }
        std::ifstream f(name, std::ios::binary);
        std::ostringstream ss; ss << f.rdbuf();
        res.set_content(ss.str(), "application/pdf");
        res.set_header("Content-Disposition", "attachment; filename=\"" + name + "\"");
    });

    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(getIndexHtml(), "text/html");
    });

    svr.Get("/icon.svg", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("docs/icon.svg", std::ios::binary);
        if (!f) { res.status = 404; res.set_content("no icon", "text/plain"); return; }
        std::ostringstream ss; ss << f.rdbuf();
        res.set_content(ss.str(), "image/svg+xml");
    });

    std::cout << "Mini-Obsidian running at http://127.0.0.1:" << port << std::endl;
    svr.listen("127.0.0.1", port);
}