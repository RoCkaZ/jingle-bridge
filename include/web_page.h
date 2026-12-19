#pragma once

#include <Arduino.h>

// Single-page web UI. Talks to the JSON API in web_ui.cpp.
static const char kIndexHtml[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Christmas lights</title>
<style>
:root{--bg:#0e160e;--card:#172217;--ink:#eef3ea;--muted:#9aaf98;--line:#314632;--accent:#d4a017;--solo:#3f9a62;--dis:#6b7280;--pad:max(12px,env(safe-area-inset-left))}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;font:16px/1.45 system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--ink);padding-bottom:2rem}
header{padding:1rem var(--pad) .4rem}
header h1{margin:0;font-size:1.35rem}
header p{margin:.3rem 0 0;color:var(--muted);font-size:.92rem}
nav{display:flex;gap:.5rem;padding:.5rem var(--pad) .9rem;position:sticky;top:0;background:rgba(14,22,14,.94);backdrop-filter:blur(8px);z-index:5;border-bottom:1px solid var(--line)}
nav button{flex:1;min-height:44px;border-radius:10px;border:1px solid var(--line);background:transparent;color:var(--ink);font-weight:600;font-size:1rem}
nav button.active{background:var(--accent);border-color:var(--accent);color:#1a1405}
main{padding:.8rem var(--pad);max-width:720px;margin:0 auto}
.panel{display:none}.panel.active{display:block}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:1rem;margin-bottom:.85rem}
.card h2,.card h3{margin:0 0 .35rem;font-size:1.1rem}
.blurb,.hint{color:var(--muted);font-size:.9rem;margin:.25rem 0 .7rem}
.now{font-size:1.2rem;font-weight:600;margin:.2rem 0 .2rem}
label.row{display:flex;align-items:center;justify-content:space-between;gap:.5rem;margin:.85rem 0 .35rem;color:var(--muted);font-size:.9rem}
button.help{flex:none;width:32px;height:32px;border-radius:50%;border:1px solid var(--line);background:#0c140e;color:var(--accent);font-weight:700}
.helpbox{display:none;margin:.25rem 0 .5rem;padding:.65rem;border-radius:8px;background:#0c140e;border:1px solid var(--line);color:var(--muted);font-size:.88rem}
.helpbox.open{display:block}
input[type=range]{width:100%;height:36px;margin:0}
.val{color:var(--ink);font-variant-numeric:tabular-nums;font-weight:600}
.btn-row{display:flex;gap:.45rem;flex-wrap:wrap;margin:.4rem 0;align-items:center}
button.tog,button.primary,button.secondary,button.danger{min-height:44px;border:0;border-radius:10px;padding:.65rem 1rem;font-weight:600;font-size:1rem}
button.tog{background:#243328;color:var(--ink);border:1px solid var(--line)}
button.tog.on-solo{background:var(--solo);color:#04140a;border-color:var(--solo)}
button.tog.on-dis{background:var(--dis);color:#fff}
button.primary{background:var(--accent);color:#1a1405}
button.secondary{background:#2a3f31;color:var(--ink)}
button.danger{background:#c45c4a;color:#fff}
button{transition:transform .08s,filter .08s}
button:active{transform:scale(.96);filter:brightness(1.3)}
button:disabled{opacity:.45}
.checks{display:flex;flex-wrap:wrap;gap:.8rem;align-items:center;justify-content:space-between;margin:.6rem 0}
.checks label{color:var(--ink);display:flex;gap:.5rem;align-items:center;min-height:44px}
.checks input[type=checkbox]{width:22px;height:22px}
input[type=text],input[type=password],input[type=number],input[type=file],select{width:100%;min-height:44px;padding:.65rem;border-radius:10px;border:1px solid var(--line);background:#0c140e;color:var(--ink);font-size:1rem}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:.6rem}
.status{margin-top:.7rem;padding:.75rem;border-radius:10px;background:#0c140e;border:1px solid var(--line);color:var(--muted);white-space:pre-wrap;font-size:.88rem}
.status:empty{display:none}
.status.ok{color:#9be3b0;border-color:var(--solo)}
.status.err{color:#ffb4a8;border-color:#c45c4a}
.range-edit{display:grid;grid-template-columns:1fr 1fr;gap:.5rem;margin:.4rem 0 .8rem;padding:.6rem;border:1px dashed var(--line);border-radius:10px}
.range-edit h4{grid-column:1/-1;margin:0;font-size:.85rem;color:var(--muted);font-weight:600}
.choice{display:flex;gap:.4rem;margin:.2rem 0 .4rem}
.choice button{flex:1;min-height:44px;border-radius:10px;border:1px solid var(--line);background:#243328;color:var(--ink);font-weight:600;font-size:.95rem}
.choice button.on{background:var(--accent);color:#1a1405;border-color:var(--accent)}
.toast{position:fixed;left:50%;bottom:1.2rem;transform:translateX(-50%);padding:.75rem 1.2rem;border-radius:12px;font-weight:700;opacity:0;transition:opacity .2s;pointer-events:none;z-index:20;background:var(--solo);color:#04140a;max-width:90vw;text-align:center}
.toast.err{background:#c45c4a;color:#fff}
.toast.show{opacity:1}
#save-show.dirty::after{content:' •';color:var(--accent)}
.entry{padding:.6rem .7rem;margin-bottom:.55rem}
.entry.dimmed .entry-head{opacity:.5}
.entry.playing{border-color:var(--accent);box-shadow:0 0 0 1px var(--accent) inset}
.entry-head{display:flex;gap:.5rem;align-items:center}
.entry-open{flex:1;display:flex;gap:.6rem;align-items:center;text-align:left;background:transparent;border:0;color:var(--ink);padding:.3rem 0;min-height:48px;font-size:1rem}
.entry-open .num{flex:none;width:2rem;height:2rem;border-radius:50%;background:#0c140e;border:1px solid var(--line);display:flex;align-items:center;justify-content:center;font-weight:700;font-size:.9rem}
.etxt{flex:1;min-width:0}
.ename{color:var(--muted);font-weight:400}
.esub{display:block;color:var(--muted);font-size:.85rem}
.ptag{color:var(--accent);font-weight:600}
.chev{color:var(--muted);font-size:.8rem}
.entry-btns{display:flex;gap:.35rem}
.entry-btns button.tog{padding:.5rem .7rem;font-size:.92rem}
.entry-body{border-top:1px solid var(--line);margin-top:.5rem;padding-top:.3rem}
.picker{display:grid;grid-template-columns:1fr 1fr;gap:.45rem;margin-top:.5rem}
.picker button{min-height:56px;border-radius:10px;border:1px solid var(--line);background:#243328;color:var(--ink);font-weight:600;text-align:left;padding:.5rem .7rem}
.picker small{display:block;color:var(--muted);font-weight:400;font-size:.78rem}
.report-err{color:#ffb4a8}.report-warn{color:#f3d58a}
@media(max-width:520px){.grid2,.picker{grid-template-columns:1fr}}
</style>
</head>
<body>
<header>
  <h1>Christmas lights</h1>
  <p>Touch-friendly show controls · <span id="fw-label">fw …</span></p>
</header>
<nav>
  <button type="button" class="active" id="tab-fx">Sequence</button>
  <button type="button" id="tab-set">Settings</button>
</nav>
<main>
<section id="panel-fx" class="panel active">
  <div class="card">
    <h2>Now playing</h2>
    <div class="now" id="now-playing">—</div>
    <p class="hint" id="mode-line"></p>
    <div class="btn-row">
      <button class="primary" type="button" id="next">Next ▶</button>
      <button class="secondary" type="button" id="whole" style="display:none">Play whole sequence</button>
      <button class="secondary" type="button" id="power">Turn lights off</button>
      <button type="button" class="help" data-help="playbtns">?</button>
    </div>
    <div class="helpbox" id="help-playbtns"><b>Next</b> does the same as a short press on the box button: it plays the next enabled entry on its own (Solo). After the last entry it goes back to the whole sequence.<br><b>Play whole sequence</b> ends Solo.<br><b>Turn lights off</b> switches the lights off completely (same as a long press on the box button); any press turns them back on.<br>Changes made here are kept after a restart only when you press Save to memory. Changes made with the box button are remembered by themselves.</div>
    <div id="bright-wrap"></div>
    <div id="mix-wrap"></div>
    <div class="btn-row">
      <button class="secondary" type="button" id="save-show">Save to memory</button>
      <button type="button" class="help" data-help="savebtn">?</button>
    </div>
    <div class="helpbox" id="help-savebtn">Everything you change on this page works right away but is forgotten after a power cut until you press this. A dot on the button means there are unsaved changes. Saving also remembers the current Solo choice.</div>
    <p class="hint" id="dirty-note"></p>
    <div class="status" id="fx-status"></div>
  </div>
  <div class="card">
    <div style="display:flex;justify-content:space-between;align-items:center;gap:.5rem">
      <h2 style="margin:0">Sequence</h2>
      <span class="hint" id="seq-count" style="margin:0"></span>
      <button type="button" class="help" data-help="seqhelp">?</button>
    </div>
    <div class="helpbox" id="help-seqhelp">The entries play from top to bottom, then start again. Tap an entry to change its settings. <b>Solo</b> plays only that entry, over and over (even if it is disabled). <b>Disable</b> skips an entry without deleting it. The same effect can be added many times, each with its own settings.</div>
  </div>
  <div id="seq-list"></div>
  <div class="card">
    <div class="btn-row">
      <button class="primary" type="button" id="add-btn">+ Add effect</button>
      <button type="button" class="help" data-help="addhelp">?</button>
    </div>
    <div class="helpbox" id="help-addhelp">Pick an effect to add. It goes right after the entry that is open, or at the end when none is open, and starts with that effect's default settings.</div>
    <div class="picker" id="add-picker" style="display:none"></div>
  </div>
</section>
<section id="panel-set" class="panel">
  <div class="card">
    <h2>Sequence file</h2>
    <p class="hint">Save the whole sequence as a file, change it (by hand or with an AI assistant) and load it back. The file layout is explained in <b>docs/SEQUENCE_JSON.md</b> in the project folder.</p>
    <div class="btn-row">
      <button class="primary" type="button" id="dl-seq">Download sequence file</button>
      <button type="button" class="help" data-help="dlhelp">?</button>
    </div>
    <div class="helpbox" id="help-dlhelp">Downloads the sequence exactly as it is playing now, including changes that are not saved yet. Wi‑Fi and hardware settings are never in this file.</div>
    <label class="row"><span>Load a sequence file</span><button type="button" class="help" data-help="ulhelp">?</button></label>
    <div class="helpbox" id="help-ulhelp">Choose a .json sequence file. The controller checks it first and lists any problems by entry number — nothing changes until you press one of the load buttons. “Try it” plays the file without saving; “Load and save” also keeps it after a restart.</div>
    <input id="import-file" type="file" accept=".json,application/json">
    <div class="status" id="import-report"></div>
    <div class="btn-row" id="import-actions" style="display:none">
      <button class="secondary" type="button" id="import-try">Try it (not saved)</button>
      <button class="primary" type="button" id="import-save">Load and save</button>
    </div>
    <div class="btn-row">
      <button class="danger" type="button" id="factory">Start over with the factory sequence</button>
      <button type="button" class="help" data-help="facthelp">?</button>
    </div>
    <div class="helpbox" id="help-facthelp">Replaces the sequence with one entry of each effect, all with their default settings. It isn't saved until you press Save to memory, so a restart brings your saved sequence back.</div>
  </div>
  <div class="card">
    <h2>Colors</h2>
    <p class="hint">If white and yellow are swapped on the wires, turn this on. The White / Yellow mix on the Sequence tab still means the same thing.</p>
    <div class="checks"><label><input id="swap-colors" type="checkbox"> Swap white ↔ yellow outputs</label>
      <button type="button" class="help" data-help="swap-col">?</button></div>
    <div class="helpbox" id="help-swap-col">Reverses which physical LED string is treated as white vs yellow. Use this when "White 100%" lights the yellow string.</div>
    <div class="btn-row"><button class="primary" type="button" id="apply-colors">Save color settings</button></div>
    <div class="status" id="colors-status"></div>
  </div>
  <div class="card">
    <h2>Crash log</h2>
    <p class="hint">Unexpected restarts (watchdog, brownout, panic), newest first, with what the controller was doing just before.</p>
    <div class="status" id="crash-log">Loading…</div>
    <div class="btn-row"><button class="secondary" type="button" id="crash-clear">Clear crash log</button></div>
  </div>
  <div class="card">
    <h2>This controller’s own Wi‑Fi</h2>
    <p class="hint">Usually off. Hold the box button while powering on, or press Turn hotspot on now. The hotspot switches itself off after 10 minutes with nobody connected, or after 15 minutes without anyone using this page.</p>
    <div class="status" id="ap-status">Loading…</div>
    <div class="btn-row">
      <button class="secondary" type="button" id="ap-on">Turn hotspot on now</button>
      <button class="secondary" type="button" id="ap-off">Turn hotspot off</button>
    </div>
  </div>
  <div class="card">
    <h2>Home or office Wi‑Fi</h2>
    <p class="hint">Join your normal network so you can open this page from home. After joining, try <b id="mdns-hint">http://xmas.local/</b>.</p>
    <label class="row"><span>Network name</span><button type="button" class="help" data-help="wifi-ssid">?</button></label>
    <div class="helpbox" id="help-wifi-ssid">The name of your home/office Wi‑Fi.</div>
    <input id="ssid" type="text" maxlength="32" autocomplete="off">
    <label class="row"><span>Password</span><button type="button" class="help" data-help="wifi-pass">?</button></label>
    <div class="helpbox" id="help-wifi-pass">Leave blank to keep the password already saved on the controller.</div>
    <input id="pass" type="password" maxlength="64" autocomplete="off" placeholder="leave blank to keep saved">
    <div class="checks">
      <label><input id="sta-ena" type="checkbox"> Connect to this network</label>
      <label><input id="dhcp" type="checkbox" checked> Get address automatically</label>
    </div>
    <div id="static-fields" class="grid2" style="display:none">
      <div><label class="row"><span>Fixed IP</span></label><input id="ip" type="text"></div>
      <div><label class="row"><span>Gateway</span></label><input id="gw" type="text"></div>
      <div><label class="row"><span>Subnet</span></label><input id="mask" type="text"></div>
      <div><label class="row"><span>DNS</span></label><input id="dns" type="text"></div>
    </div>
    <div class="btn-row">
      <button class="primary" type="button" id="save-wifi">Save network settings</button>
      <button class="secondary" type="button" id="refresh">Refresh</button>
    </div>
  </div>
  <div class="card">
    <h2>Hardware brightness limit</h2>
    <p class="hint">Hard ceiling on how long the LEDs are driven in each tiny time slice (what a scope shows as on-time). Raising this increases peak current. Changing it asks for confirmation and saves immediately.</p>
    <div id="max-duty-wrap"></div>
    <div class="btn-row">
      <button class="danger" type="button" id="apply-max-duty">Apply hardware limit</button>
    </div>
    <div class="status" id="max-duty-status"></div>
  </div>
  <div class="card">
    <h2>Brightness curve</h2>
    <p class="hint">Makes the brightness sliders feel more even. Saved immediately and kept after a restart.</p>
    <div id="gamma-wrap"></div>
    <div class="btn-row">
      <button class="primary" type="button" id="apply-gamma">Save brightness curve</button>
    </div>
    <div class="status" id="gamma-status"></div>
  </div>
  <div class="card">
    <h2>Slider limits</h2>
    <p class="hint">The lowest and highest values each slider can reach. Limits are shared by every entry of the same effect. Saved with the button below.</p>
    <div id="ranges-list"></div>
    <div class="btn-row">
      <button class="primary" type="button" id="save-limits">Save slider limits</button>
      <button class="secondary" type="button" id="reset-limits">Back to full ranges</button>
    </div>
    <div class="status" id="limits-status"></div>
  </div>
  <div class="card">
    <h2>Update software</h2>
    <p class="hint">Upload a firmware .bin. The controller restarts after a good upload.</p>
    <input id="fw" type="file" accept=".bin">
    <div class="btn-row"><button class="danger" type="button" id="upload">Upload</button></div>
    <div class="status" id="ota-status"></div>
  </div>
</section>
</main>
<div class="toast" id="toast" role="status" aria-live="polite"></div>
<script>
const $ = id => document.getElementById(id);
const esc = s => String(s==null?'':s).replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
let types=[], typeByKey={}, meta=null, seq=null, limits=null, status=null, openUid=0, dragQuietUntil=0;
function noteDrag(){ dragQuietUntil = Date.now() + 4000; }

// The ESP32 web server copes badly with parallel connections: one request at a time.
let httpChain = Promise.resolve();
function request(url, opts){
  const run = () => fetch(url, opts).then(async r => {
    const text = await r.text();
    const ct = r.headers.get('content-type')||'';
    let data = text;
    if(ct.indexOf('json')>=0){ try{ data = JSON.parse(text); }catch(e){} }
    return {ok:r.ok, status:r.status, data};
  });
  const p = httpChain.then(run, run);
  httpChain = p.catch(()=>{});
  return p;
}
async function api(url, opts){
  const r = await request(url, opts);
  if(!r.ok) throw new Error(typeof r.data==='string' && r.data ? r.data : ('HTTP '+r.status));
  return r.data;
}
function post(url, body){
  return api(url, {method:'POST', headers:{'Content-Type':'application/json'},
    body: typeof body==='string' ? body : JSON.stringify(body||{})});
}

function showToast(text, isErr){
  const t=$('toast'); t.textContent=text; t.classList.toggle('err', !!isErr); t.classList.add('show');
  clearTimeout(showToast.timer); showToast.timer=setTimeout(()=>t.classList.remove('show'), 2400);
}
function setStatus(id, text, kind){
  const el=$(id); el.classList.remove('ok','err'); if(kind) el.classList.add(kind); el.textContent=text||'';
}

function showTab(name){
  const fx = name==='fx';
  $('tab-fx').classList.toggle('active', fx); $('tab-set').classList.toggle('active', !fx);
  $('panel-fx').classList.toggle('active', fx); $('panel-set').classList.toggle('active', !fx);
}
$('tab-fx').onclick = () => showTab('fx');
$('tab-set').onclick = () => { showTab('set'); loadStatus().catch(()=>{}); };
document.body.addEventListener('click', e => {
  const b = e.target.closest('button.help'); if(!b) return;
  const box = $('help-'+b.dataset.help); if(box) box.classList.toggle('open');
});

function sliderField({id, label, help, min, max, step, value, unit, fmt}){
  const u = unit ? ` (${unit})` : '';
  return `<label class="row"><span>${esc(label)}${u}: <span class="val" id="val-${id}">${fmt?fmt(value):value}</span></span>
    <button type="button" class="help" data-help="${id}">?</button></label>
    <div class="helpbox" id="help-${id}">${help||''}</div>
    <input id="${id}" type="range" min="${min}" max="${max}" step="${step}" value="${value}">`;
}
function bindSlider(el, onInput, fmt){
  if(!el) return;
  const paint = () => { const v=$('val-'+el.id); if(v) v.textContent = fmt ? fmt(el.value) : el.value; };
  paint();
  el.addEventListener('input', () => { paint(); onInput && onInput(Number(el.value)); });
}
function formatMix(v){ const w=Math.round(Number(v)); return `White ${w}% · Yellow ${100-w}%`; }
// Slider range: the saved limits, widened if the value itself lies outside them.
function rng(lim, fb, v){ lim = lim || fb; return {min:Math.min(lim.min, v), max:Math.max(lim.max, v)}; }

// ---------------------------------------------------------------- live edits
const pending = new Map();
let pendingBright=null, pendingMix=null, patchTimer=null, flushing=null;
function schedule(){ noteDrag(); clearTimeout(patchTimer); patchTimer=setTimeout(()=>flushNow().catch(e=>setStatus('fx-status', String(e.message||e), 'err')), 350); }
function flushNow(){
  clearTimeout(patchTimer);
  if(!flushing) flushing = (async () => {
    while(pending.size || pendingBright!=null || pendingMix!=null){
      if(pendingBright!=null){ const v=pendingBright; pendingBright=null; applyAck(await post('/api/brightness',{globalBrightness:v})); continue; }
      if(pendingMix!=null){ const v=pendingMix; pendingMix=null; applyAck(await post('/api/mix',{whitePercent:v})); continue; }
      const [uid, body] = pending.entries().next().value; pending.delete(uid);
      applyAck(await post('/api/entry', body));
    }
  })().finally(()=>{ flushing=null; });
  return flushing;
}
function patchEntry(uid, fields){
  const cur = pending.get(uid) || {uid};
  if(fields.params){ cur.params = Object.assign(cur.params||{}, fields.params); }
  for(const k in fields){ if(k!=='params') cur[k]=fields[k]; }
  pending.set(uid, cur);
  setDirty(true);
  schedule();
}
function applyAck(a){
  if(!a || typeof a!=='object') return;
  if('dirty' in a) setDirty(a.dirty);
  if('soloIndex' in a && seq){ seq.solo = a.soloIndex>=0 ? a.soloIndex+1 : null; paintSolo(); }
}
function setDirty(d){
  if(seq) seq.dirty = d;
  $('save-show').classList.toggle('dirty', !!d);
  $('dirty-note').textContent = d ? 'You have changes that are not saved yet.' : '';
}

// ---------------------------------------------------------------- top card
function renderTop(){
  const br = (limits && limits.globalBrightness) || {min:0,max:100};
  const wr = (limits && limits.whitePercent) || {min:0,max:100};
  $('bright-wrap').innerHTML = sliderField({id:'bright', label:'Overall brightness', unit:'%',
    help:'Master brightness for the whole show. Each entry also has Effect brightness that multiplies with this (50% overall × 30% effect ≈ 15%).',
    ...rng(br, br, seq.globalBrightness), step:1, value:seq.globalBrightness});
  bindSlider($('bright'), v => { seq.globalBrightness=v; pendingBright=v; setDirty(true); schedule(); });
  $('mix-wrap').innerHTML = sliderField({id:'mix', label:'White / Yellow mix', unit:'',
    help:'Tints every entry. In the middle (White 50% · Yellow 50%) every effect looks exactly as designed. Toward White, the yellow parts of every effect get dimmer; toward Yellow, the white parts do. At either end one color disappears completely. If the colors look backwards, use Swap white ↔ yellow in Settings.',
    ...rng(wr, wr, seq.whitePercent), step:1, value:seq.whitePercent, fmt:formatMix});
  bindSlider($('mix'), v => { seq.whitePercent=v; pendingMix=v; setDirty(true); schedule(); }, formatMix);
}

// ---------------------------------------------------------------- sequence list
function typeOf(e){ return typeByKey[e.type] || types[0]; }
function entrySub(e){ return `${e.durationSec} s · ${e.brightness}%${e.disabled?' · disabled':''}`; }
function isSolo(i){ return seq.solo === i+1; }

function paramHtml(e, p, lim, id){
  const v = e.params[p.key];
  const hid = `${id}p_${p.key}`;
  if(p.kind==='toggle'){
    return `<div class="checks"><label><input type="checkbox" class="p-tog" data-key="${p.key}" ${v?'checked':''}> ${esc(p.label)}</label>
      <button type="button" class="help" data-help="${hid}">?</button></div>
      <div class="helpbox" id="help-${hid}">${esc(p.help)}</div>`;
  }
  if(p.kind==='choice'){
    return `<label class="row"><span>${esc(p.label)}</span><button type="button" class="help" data-help="${hid}">?</button></label>
      <div class="helpbox" id="help-${hid}">${esc(p.help)}</div>
      <div class="choice" data-key="${p.key}">${p.choices.map((c,i)=>`<button type="button" data-v="${c}" class="${c===v?'on':''}">${esc(p.choiceLabels[i])}</button>`).join('')}</div>`;
  }
  const r = (lim.params && lim.params[p.key]) || {min:p.min, max:p.max};
  return sliderField({id:hid, label:p.label, unit:p.unit, help:esc(p.help), ...rng(r, r, Number(v)), step:p.step, value:Number(v)});
}

function entryBody(e, i){
  const t = typeOf(e), lim = (limits && limits.types[e.type]) || {}, id = `u${e.uid}`;
  let h = `<div class="entry-body">
    <label class="row"><span>Effect type</span><button type="button" class="help" data-help="${id}type">?</button></label>
    <div class="helpbox" id="help-${id}type">Which effect this entry plays. Changing it puts this entry's effect settings back to that effect's defaults; the name, play duration, brightness and Disable stay.</div>
    <select class="etype">${types.map(tt=>`<option value="${tt.type}" ${tt.type===e.type?'selected':''}>${esc(tt.name)}</option>`).join('')}</select>
    <p class="blurb">${esc(t.blurb)}</p>
    <label class="row"><span>Name (optional)</span><button type="button" class="help" data-help="${id}name">?</button></label>
    <div class="helpbox" id="help-${id}name">A short label so you can tell entries apart, for example “Slow fade”. Leave it empty to show only the effect name.</div>
    <input class="ename-in" type="text" maxlength="${meta.maxNameLength}" value="${esc(e.name)}" placeholder="for example: Slow fade">`;
  h += sliderField({id:`${id}dur`, label:'Play duration', unit:'seconds',
    help:'How long this entry plays before the sequence fades to the next enabled entry. While this entry is on Solo it simply keeps playing.',
    ...rng(lim.durationSec, meta.durationSec, e.durationSec), step:1, value:e.durationSec});
  h += sliderField({id:`${id}br`, label:'Effect brightness', unit:'%',
    help:'Brightness of this entry, as a share of Overall brightness (50% overall × 40% here ≈ 20%).',
    ...rng(lim.brightness, {min:0,max:100}, e.brightness), step:1, value:e.brightness});
  t.params.forEach(p => { h += paramHtml(e, p, lim, id); });
  h += `<label class="row"><span>Entry actions</span><button type="button" class="help" data-help="${id}acts">?</button></label>
    <div class="helpbox" id="help-${id}acts"><b>Move up / Move down</b> change the playing order. <b>Duplicate</b> adds a copy right below — handy for the same effect with different settings. <b>Delete</b> removes this entry (it asks first).</div>
    <div class="btn-row">
      <button type="button" class="secondary act-up" ${i===0?'disabled':''}>↑ Move up</button>
      <button type="button" class="secondary act-down" ${i===seq.entries.length-1?'disabled':''}>↓ Move down</button>
      <button type="button" class="secondary act-dup" ${seq.entries.length>=seq.max?'disabled':''}>Duplicate</button>
      <button type="button" class="danger act-del">Delete</button>
    </div></div>`;
  return h;
}

function entryHtml(e, i){
  const t = typeOf(e), open = e.uid===openUid;
  return `<div class="card entry ${e.disabled?'dimmed':''}" data-uid="${e.uid}" data-i="${i}">
    <div class="entry-head">
      <button type="button" class="entry-open" aria-expanded="${open}">
        <span class="num">${i+1}</span>
        <span class="etxt"><b>${esc(t.name)}</b>${e.name?` <span class="ename">— ${esc(e.name)}</span>`:''}
          <span class="esub"><span class="sub">${entrySub(e)}</span><span class="ptag"></span></span></span>
        <span class="chev">${open?'▲':'▼'}</span>
      </button>
      <div class="entry-btns">
        <button type="button" class="tog btn-solo ${isSolo(i)?'on-solo':''}">Solo</button>
        <button type="button" class="tog btn-dis ${e.disabled?'on-dis':''}">${e.disabled?'Disabled':'Disable'}</button>
      </div>
    </div>
    ${open?entryBody(e,i):''}
  </div>`;
}

function renderList(){
  const host = $('seq-list');
  const n = seq.entries.length;
  $('seq-count').textContent = `${n} of ${seq.max} entries`;
  host.innerHTML = n ? seq.entries.map(entryHtml).join('')
    : '<div class="card"><p class="hint">The sequence is empty. Add an effect below.</p></div>';
  host.querySelectorAll('.entry').forEach(bindEntry);
  $('add-btn').disabled = n >= seq.max;
  setDirty(seq.dirty);
  paintLive();
}

function refreshHead(card, e){
  card.classList.toggle('dimmed', e.disabled);
  card.querySelector('.sub').textContent = entrySub(e);
  const b = card.querySelector('.btn-dis');
  b.classList.toggle('on-dis', e.disabled); b.textContent = e.disabled ? 'Disabled' : 'Disable';
}

async function seqOp(body, okText){
  try{
    await flushNow();
    const r = await post('/api/seq-op', body);
    seq = r.seq; openUid = r.focus || 0;
    renderList();
    if(openUid){ const c=document.querySelector(`.entry[data-uid="${openUid}"]`); if(c) c.scrollIntoView({block:'nearest', behavior:'smooth'}); }
    if(okText) showToast(okText);
  }catch(err){ showToast(String(err.message||err), true); await loadSeq().catch(()=>{}); }
}

function bindEntry(card){
  const uid = Number(card.dataset.uid);
  const e = seq.entries.find(x => x.uid===uid); if(!e) return;
  const i = seq.entries.indexOf(e), id = `u${uid}`;
  card.querySelector('.entry-open').onclick = () => { openUid = openUid===uid ? 0 : uid; renderList();
    const c=document.querySelector(`.entry[data-uid="${uid}"]`); if(c) c.scrollIntoView({block:'nearest'}); };
  card.querySelector('.btn-solo').onclick = async () => {
    try{ await flushNow(); applyAck(await post('/api/solo', {uid: isSolo(i) ? -1 : uid})); loadStatus().catch(()=>{}); }
    catch(err){ showToast(String(err.message||err), true); }
  };
  card.querySelector('.btn-dis').onclick = () => { e.disabled = !e.disabled; refreshHead(card, e); patchEntry(uid, {disabled:e.disabled}); };
  if(e.uid!==openUid) return;

  card.querySelector('.etype').onchange = ev => {
    const nt = typeByKey[ev.target.value];
    if(!confirm(`Change entry ${i+1} to ${nt.name}? Its effect settings go back to the ${nt.name} defaults.`)){ ev.target.value = e.type; return; }
    seqOp({op:'type', uid, type:nt.type});
  };
  const nameIn = card.querySelector('.ename-in');
  nameIn.addEventListener('input', () => { e.name = nameIn.value; patchEntry(uid, {name:e.name}); });
  nameIn.addEventListener('change', () => renderList());
  bindSlider($(`${id}dur`), v => { e.durationSec=v; refreshHead(card, e); patchEntry(uid, {durationSec:v}); });
  bindSlider($(`${id}br`), v => { e.brightness=v; refreshHead(card, e); patchEntry(uid, {brightness:v}); });
  const t = typeOf(e);
  t.params.forEach(p => {
    if(p.kind==='number') bindSlider($(`${id}p_${p.key}`), v => { e.params[p.key]=v; patchEntry(uid, {params:{[p.key]:v}}); });
  });
  card.querySelectorAll('.p-tog').forEach(el => el.addEventListener('change', () => {
    e.params[el.dataset.key] = el.checked; patchEntry(uid, {params:{[el.dataset.key]:el.checked}});
  }));
  card.querySelectorAll('.choice').forEach(box => box.querySelectorAll('button').forEach(b => b.onclick = () => {
    box.querySelectorAll('button').forEach(o => o.classList.toggle('on', o===b));
    e.params[box.dataset.key] = b.dataset.v; patchEntry(uid, {params:{[box.dataset.key]:b.dataset.v}});
  }));
  if(e.type==='softBreath') linkMinMax(e, id, 'minLevel', 'maxLevel');
  card.querySelector('.act-up').onclick = () => seqOp({op:'move', uid, to:i-1});
  card.querySelector('.act-down').onclick = () => seqOp({op:'move', uid, to:i+1});
  card.querySelector('.act-dup').onclick = () => seqOp({op:'duplicate', uid}, 'Copy added below');
  card.querySelector('.act-del').onclick = () => {
    if(!confirm(`Delete entry ${i+1} (${typeOf(e).name}${e.name?' — '+e.name:''})?`)) return;
    seqOp({op:'remove', uid}, 'Entry deleted');
  };
}

// Keeps a minimum slider at or below its maximum: dragging one past the other pushes it along.
function linkMinMax(e, id, loKey, hiKey){
  const lo=$(`${id}p_${loKey}`), hi=$(`${id}p_${hiKey}`); if(!lo||!hi) return;
  const sync=(moved, other, otherKey, pushUp)=>{
    const m=Number(moved.value), o=Number(other.value);
    if(pushUp ? m>o : m<o){
      other.value=m; const v=$('val-'+other.id); if(v) v.textContent=other.value;
      e.params[otherKey]=Number(other.value); patchEntry(e.uid, {params:{[otherKey]:Number(other.value)}});
    }
  };
  lo.addEventListener('input', ()=>sync(lo, hi, hiKey, true));
  hi.addEventListener('input', ()=>sync(hi, lo, loKey, false));
}

function paintSolo(){
  document.querySelectorAll('.entry').forEach(c => c.querySelector('.btn-solo').classList.toggle('on-solo', isSolo(Number(c.dataset.i))));
  $('whole').style.display = seq && seq.solo ? '' : 'none';
}

function paintLive(){
  if(!status || !seq) return;
  const pi = status.playingIndex, pe = pi>=0 ? seq.entries[pi] : null;
  let now;
  if(!status.on) now = 'Lights are off';
  else if(pi<0) now = 'Nothing to play — the sequence is empty or every entry is disabled';
  else now = `${pi+1}. ${status.currentName}${pe && pe.name ? ' — '+pe.name : ''}${status.fading?' (fading…)':''}`;
  $('now-playing').textContent = now;
  $('mode-line').textContent = seq.solo ? `Solo: only entry ${seq.solo} plays, over and over.` : 'Playing the whole sequence: enabled entries, top to bottom.';
  $('power').textContent = status.on ? 'Turn lights off' : 'Turn lights on';
  document.querySelectorAll('.entry').forEach(c => {
    const playing = status.on && Number(c.dataset.uid)===status.playingUid;
    c.classList.toggle('playing', playing);
    c.querySelector('.ptag').textContent = playing ? ' · ▶ playing' : '';
  });
  paintSolo();
}

// ---------------------------------------------------------------- loading
async function loadSeq(){
  seq = await api('/api/sequence?ui=1');
  if(openUid && !seq.entries.some(e=>e.uid===openUid)) openUid = 0;
  renderTop(); renderList();
}
async function loadStatus(){
  const s = await api('/api/status');
  status = s;
  $('fw-label').textContent = 'fw '+s.fw;
  $('mdns-hint').textContent = s.mdns || 'http://xmas.local/';
  let ap = s.apEnabled
    ? `Setup hotspot ON — join ${s.apSsid}, open http://${s.apIp}/\nPhones connected: ${s.apClients}`
    : `Setup hotspot OFF — hold the box button while powering on, or use Turn hotspot on now.`;
  ap += `\nHome Wi‑Fi: ${s.staStatus}` + (s.staIp?` — http://${s.staIp}/`:'') + (s.mdns?`\nName: ${s.mdns}`:'');
  ap += `\nMemory free: ${s.freeHeap} (lowest ${s.minFreeHeap}) · last restart: ${s.resetReason} · running ${fmtUptime(s.uptimeSec)}`;
  $('ap-status').textContent = ap;
  renderCrashLog(s.crashLog||[]);
  const editingWifi = document.activeElement && ['ssid','pass','ip','gw','mask','dns'].includes(document.activeElement.id);
  if(!editingWifi){
    $('sta-ena').checked=!!s.staEnabled; $('ssid').value=s.staSsid||'';
    $('dhcp').checked=!!s.useDhcp; $('ip').value=s.ip||''; $('gw').value=s.gateway||'';
    $('mask').value=s.subnet||''; $('dns').value=s.dns||'';
    $('static-fields').style.display = $('dhcp').checked ? 'none':'grid';
  }
  $('swap-colors').checked = !!s.swapColors;
  if(!$('max-duty')) renderMaxDuty(s.maxDutyPercent ?? 90);
  if(!$('gamma')) renderGamma(s.brightnessGamma ?? 2.2);
  if(seq){
    if(s.rev !== seq.rev){ await loadSeq(); }
    seq.solo = s.soloIndex>=0 ? s.soloIndex+1 : null;
    if(!pending.size && pendingBright==null && pendingMix==null) setDirty(s.dirty);
  }
  paintLive();
}
function fmtUptime(sec){
  sec = Number(sec)||0; const d=Math.floor(sec/86400), h=Math.floor(sec%86400/3600), m=Math.floor(sec%3600/60);
  return d ? `${d} d ${h} h` : h ? `${h} h ${m} min` : `${m} min ${sec%60} s`;
}
const WIFI_TEXT = {0:'idle',1:'network not found',3:'connected',4:'failed',5:'connection lost',6:'not connected',255:'off'};
function renderCrashLog(rows){
  const cl=$('crash-log');
  if(!rows.length){ cl.textContent='No unexpected restarts recorded.'; return; }
  cl.textContent = rows.map((e,i)=>{
    let s = `${i+1}. ${e.reason} · fw ${e.fw}`;
    if(e.snapshot){
      s += e.epoch ? ` · ${new Date(e.epoch*1000).toLocaleString()}` : ' · time unknown';
      s += ` · had been running ${fmtUptime(e.uptimeSec)}`;
      s += `\n   was ${e.stage}; last action “${e.lastAction||'none'}” ${e.lastAction ? (e.lastActionAgoMs/1000).toFixed(1)+' s before' : ''}`;
      s += `\n   playing: ${e.entryNo ? 'entry '+e.entryNo+' ('+e.effect+')' : 'nothing'} · lights ${e.lightsOn?'on':'off'} · home Wi‑Fi ${WIFI_TEXT[e.wifiStatus]||e.wifiStatus} · hotspot ${e.hotspotOn?'on':'off'}`;
      s += `\n   memory free ${e.freeHeap} · longest pause ${e.maxLoopGapMs} ms`;
    } else {
      s += ' · no details (from before this feature or after a power cut)';
    }
    s += `\n   chip codes: ${e.hw}`;
    return s;
  }).join('\n');
}
$('crash-clear').onclick = async () => {
  if(!confirm('Clear the crash log?')) return;
  try{ status = await post('/api/crash-log/clear'); renderCrashLog(status.crashLog||[]); }catch(e){ showToast(String(e.message||e), true); }
};

// ---------------------------------------------------------------- top buttons
$('next').onclick = async () => { try{ await flushNow(); status = await post('/api/next'); seq.solo = status.soloIndex>=0?status.soloIndex+1:null; setDirty(status.dirty); paintLive(); }catch(e){ showToast(String(e.message||e), true); } };
$('whole').onclick = async () => { try{ await flushNow(); status = await post('/api/whole'); seq.solo = null; setDirty(status.dirty); paintLive(); }catch(e){ showToast(String(e.message||e), true); } };
$('power').onclick = async () => { try{ status = await post('/api/power', {on: !status.on}); paintLive(); }catch(e){ showToast(String(e.message||e), true); } };
$('save-show').onclick = async () => {
  const btn=$('save-show');
  if(btn.disabled) return;
  btn.disabled=true; btn.textContent='Saving…'; setStatus('fx-status', 'Saving to memory…');
  try{
    await flushNow();
    applyAck(await post('/api/save'));
    const at=new Date().toLocaleTimeString([], {hour:'2-digit',minute:'2-digit'});
    btn.textContent='Saved ✓';
    setStatus('fx-status', `Saved to memory at ${at}. These settings will come back after a restart.`, 'ok');
    showToast('Saved to memory ✓');
  }catch(e){
    btn.textContent='Save failed';
    setStatus('fx-status', 'Not saved: '+String(e.message||e), 'err');
    showToast('Save failed — try again', true);
  }
  setTimeout(()=>{ btn.disabled=false; btn.textContent='Save to memory'; }, 1800);
};
$('add-btn').onclick = () => {
  const pk=$('add-picker');
  if(pk.style.display!=='none'){ pk.style.display='none'; return; }
  pk.innerHTML = types.map(t=>`<button type="button" data-t="${t.type}">${esc(t.name)}<small>${esc(t.blurb)}</small></button>`).join('');
  pk.querySelectorAll('button').forEach(b => b.onclick = () => {
    pk.style.display='none';
    seqOp({op:'add', type:b.dataset.t, uid: openUid || undefined}, typeByKey[b.dataset.t].name+' added');
  });
  pk.style.display='';
};

// ---------------------------------------------------------------- sequence file
let importText = null;
$('dl-seq').onclick = async () => {
  try{
    await flushNow();
    const data = await api('/api/sequence');
    const blob = new Blob([JSON.stringify(data, null, 2)], {type:'application/json'});
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = `xmas-sequence-${new Date().toISOString().slice(0,10)}.json`;
    document.body.appendChild(a); a.click(); a.remove();
    setTimeout(()=>URL.revokeObjectURL(a.href), 5000);
  }catch(e){ showToast(String(e.message||e), true); }
};
function showReport(r, title){
  const el=$('import-report'); el.classList.remove('ok','err');
  const d = r.data && typeof r.data==='object' ? r.data : {ok:false, errors:[String(r.data)], warnings:[]};
  const lines=[title];
  (d.errors||[]).forEach(x=>lines.push('✗ '+x));
  if((d.errorCount||0) > (d.errors||[]).length) lines.push(`… and ${d.errorCount-(d.errors||[]).length} more problems`);
  (d.warnings||[]).forEach(x=>lines.push('! '+x));
  el.innerHTML = lines.map(l => `<div class="${l.startsWith('✗')?'report-err':l.startsWith('!')?'report-warn':''}">${esc(l)}</div>`).join('');
  el.classList.add(d.ok ? 'ok' : 'err');
  return d;
}
$('import-file').onchange = async () => {
  const f = $('import-file').files[0]; $('import-actions').style.display='none'; importText=null;
  if(!f) return;
  try{
    importText = await f.text();
    const r = await request('/api/sequence?check=1', {method:'POST', headers:{'Content-Type':'application/json'}, body:importText});
    const d = r.data && typeof r.data==='object' ? r.data : {};
    const d2 = showReport(r, d.ok ? `“${f.name}” looks good: ${d.entries} entries. Nothing has changed yet.` : `“${f.name}” can't be loaded:`);
    $('import-actions').style.display = d2.ok ? '' : 'none';
  }catch(e){ setStatus('import-report', String(e.message||e), 'err'); }
};
async function doImport(save){
  if(!importText) return;
  try{
    await flushNow();
    const r = await request('/api/sequence'+(save?'?save=1':''), {method:'POST', headers:{'Content-Type':'application/json'}, body:importText});
    const d = r.data && typeof r.data==='object' ? r.data : {};
    if(!d.applied){ showReport(r, 'Not loaded:'); return; }
    openUid = 0; await loadSeq(); await loadStatus();
    const msg = save ? (d.saved ? 'Loaded and saved ✓' : 'Loaded, but saving failed: '+(d.saveError||'')) : 'Loaded — press Save to memory to keep it';
    showReport(r, msg); showToast(msg, save && !d.saved);
    $('import-actions').style.display='none';
  }catch(e){ showToast(String(e.message||e), true); }
}
$('import-try').onclick = () => doImport(false);
$('import-save').onclick = () => doImport(true);
$('factory').onclick = () => {
  if(!confirm('Replace the sequence with the factory sequence? Your saved sequence stays in memory until you press Save.')) return;
  seqOp({op:'factory'}, 'Factory sequence loaded — not saved yet');
};

// ---------------------------------------------------------------- settings
$('dhcp').onchange = () => { $('static-fields').style.display = $('dhcp').checked ? 'none':'grid'; };
function renderMaxDuty(pct){
  $('max-duty-wrap').innerHTML = sliderField({id:'max-duty', label:'Maximum on-time', unit:'%',
    help:'Absolute limit for how long the LEDs can be driven in each tiny time slice. 100% means a single color can stay fully on the whole time. Higher values mean higher peak current — raise carefully after measuring.',
    min:5, max:100, step:1, value:pct});
  bindSlider($('max-duty'));
}
function renderGamma(v){
  const n = Math.round(Number(v)*10)/10;
  $('gamma-wrap').innerHTML = sliderField({id:'gamma', label:'Brightness curve', unit:'',
    help:'Your eyes notice small changes in dim light much more than the same change near full brightness. This setting bends the brightness so moving a slider feels more even from low to high. 1.0 is the old straight scale. 2.2 is the usual starting point. Higher numbers make the low end change more gently. Full brightness stays full brightness.',
    min:1, max:3, step:0.1, value:n, fmt:x => Number(x).toFixed(1)});
  bindSlider($('gamma'), null, x => Number(x).toFixed(1));
}
$('apply-colors').onclick = async () => {
  try{ status = await post('/api/colors', {swapColors: !!$('swap-colors').checked}); setStatus('colors-status', 'Saved color settings.', 'ok'); }
  catch(e){ setStatus('colors-status', String(e.message||e), 'err'); }
};
$('apply-max-duty').onclick = async () => {
  const v = Number($('max-duty').value);
  if(!confirm(`Set hardware brightness limit to ${v}%?\n\nThis raises or lowers the maximum LED on-time. Higher values increase peak current and heat. Continue?`)) return;
  try{ await post('/api/max-duty', {maxDutyPercent:v}); setStatus('max-duty-status', `Saved: hardware limit ${v}%`, 'ok'); }
  catch(e){ setStatus('max-duty-status', String(e.message||e), 'err'); }
};
$('apply-gamma').onclick = async () => {
  const v = Number($('gamma').value);
  try{
    status = await post('/api/gamma', {brightnessGamma:v});
    setStatus('gamma-status', `Saved: brightness curve ${v.toFixed(1)}`, 'ok');
  }catch(e){ setStatus('gamma-status', String(e.message||e), 'err'); }
};
function renderRanges(){
  if(!limits) return;
  const box = (title, key, r, hint) => `<div class="range-edit"><h4>${esc(title)}</h4>
    <div><input data-r="${key}" data-m="min" type="number" step="any" value="${r.min}"><div class="hint">${hint?hint+' ':''}lowest</div></div>
    <div><input data-r="${key}" data-m="max" type="number" step="any" value="${r.max}"><div class="hint">${hint?hint+' ':''}highest</div></div></div>`;
  let html = box('Overall brightness (%)', 'g|globalBrightness', limits.globalBrightness)
           + box('White / Yellow mix (white %)', 'g|whitePercent', limits.whitePercent);
  types.forEach(t => {
    const l = limits.types[t.type];
    html += `<div class="card"><h3>${esc(t.name)}</h3>`
      + box('Play duration (seconds)', `t|${t.type}|durationSec`, l.durationSec)
      + box('Effect brightness (%)', `t|${t.type}|brightness`, l.brightness);
    t.params.filter(p=>p.kind==='number').forEach(p => {
      html += box(`${p.label}${p.unit?' ('+p.unit+')':''}`, `p|${t.type}|${p.key}`, l.params[p.key]);
    });
    html += `</div>`;
  });
  $('ranges-list').innerHTML = html;
}
function collectRanges(){
  const out = {globalBrightness:{}, whitePercent:{}, types:{}};
  document.querySelectorAll('#ranges-list input[data-r]').forEach(inp => {
    const parts = inp.dataset.r.split('|'), m = inp.dataset.m, v = Number(inp.value);
    if(parts[0]==='g'){ out[parts[1]][m]=v; return; }
    const t = out.types[parts[1]] = out.types[parts[1]] || {params:{}};
    if(parts[0]==='t'){ (t[parts[2]] = t[parts[2]] || {})[m]=v; }
    else { (t.params[parts[2]] = t.params[parts[2]] || {})[m]=v; }
  });
  return out;
}
async function saveLimits(body, msg){
  try{ limits = await post('/api/limits', body); renderRanges(); renderTop(); renderList(); setStatus('limits-status', msg, 'ok'); }
  catch(e){ setStatus('limits-status', String(e.message||e), 'err'); }
}
$('save-limits').onclick = () => saveLimits(collectRanges(), 'Slider limits saved.');
$('reset-limits').onclick = () => { if(confirm('Set every slider back to its full range?')) saveLimits({reset:true}, 'All sliders back to their full ranges.'); };
$('refresh').onclick = () => loadStatus().catch(()=>{});
$('ap-on').onclick = async () => { try{ await post('/api/ap', {on:true}); await loadStatus(); }catch(e){} };
$('ap-off').onclick = async () => { try{ await post('/api/ap', {on:false}); await loadStatus(); }catch(e){} };
$('save-wifi').onclick = async () => {
  const body={staEnabled:$('sta-ena').checked, ssid:$('ssid').value, password:$('pass').value, useDhcp:$('dhcp').checked, ip:$('ip').value, gateway:$('gw').value, subnet:$('mask').value, dns:$('dns').value};
  try{
    await post('/api/wifi', body);
    $('pass').value='';
    showToast('Network settings saved');
    setTimeout(()=>loadStatus().catch(()=>{}), 1500);
  }catch(e){ alert(String(e.message||e)); }
};
$('upload').onclick = async () => {
  const f=$('fw').files[0]; if(!f) return alert('Choose a .bin');
  $('ota-status').textContent='Uploading…';
  const fd=new FormData(); fd.append('firmware', f, f.name);
  const r=await fetch('/api/ota',{method:'POST', body:fd});
  $('ota-status').textContent=await r.text();
  if(r.ok) setTimeout(()=>location.reload(), 5000);
};

// ---------------------------------------------------------------- start
(async () => {
  try{
    meta = await api('/api/effect-types');
    types = meta.types; types.forEach(t => typeByKey[t.type]=t);
    limits = await api('/api/limits');
    await loadSeq();
    await loadStatus();
    renderRanges();
  }catch(e){ setStatus('fx-status', 'Could not load: '+String(e.message||e), 'err'); }
})();
setInterval(() => {
  if(!$('panel-fx').classList.contains('active')) return;
  if(Date.now() < dragQuietUntil || flushing) return;
  loadStatus().catch(()=>{});
}, 4000);
</script>
</body>
</html>)HTML";
