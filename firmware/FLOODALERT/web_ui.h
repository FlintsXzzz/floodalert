// web_ui.h - blob HTML untuk dashboard FLOODALERT.
//
// Halaman HTML (dashboard dan riwayat) hidup di header ini agar FLOODALERT.ino
// tidak melebar. CI mengukur raw literal pertama sebagai INDEX_HTML.
// Semua baris `function` di JS sengaja diindentasi satu spasi supaya ino2cpp
// PlatformIO tidak mengira itu prototipe C++.

static const char INDEX_HTML[] PROGMEM = R"slx(<!doctype html>
<html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FLOODALERT</title>
<style>
:root{color-scheme:dark;background:#0c1015;color:#e8edf2;font:15px system-ui,sans-serif}
body{max-width:560px;margin:40px auto;padding:0 18px}
h1{font-size:20px;margin:0 0 4px}
p.sub{color:#93a1af;margin:0 0 24px;font-size:13px}
.card{background:#161d25;border:1px solid #26313d;border-radius:14px;padding:20px}
.state{font-size:30px;font-weight:650;letter-spacing:-.5px}
.state.on{color:#ff6b6b}.state.off{color:#63d297}.state.fault{color:#ffc857}
.row{display:flex;justify-content:space-between;border-top:1px solid #26313d;padding:9px 0;font-size:13px}
.row span:last-child{color:#9fb0c0}
nav{display:flex;gap:8px;margin-top:18px}
button{flex:1;background:#1d2833;color:#dce6ef;border:1px solid #2d3b49;border-radius:9px;padding:11px;cursor:pointer;font:inherit}
button[aria-pressed=true]{background:#2d6cdf;border-color:#2d6cdf;color:#fff}
footer{color:#71808f;font-size:12px;margin-top:18px}
</style></head><body>
<h1>FLOODALERT</h1><p class="sub">Peringatan ketinggian air &middot; satu tingkat</p>
<div class="card">
<div id="state" class="state off">Memuat&hellip;</div>
<div class="row"><span>Sensor</span><span id="raw">-</span></div>
<div class="row"><span>Tegangan</span><span id="volts">-</span></div>
<div class="row"><span>LED / buzzer</span><span id="out">-</span></div>
<div class="row"><span>LCD / I2C</span><span id="devices">-</span></div>
<div class="row"><span>Mode</span><span id="mode">-</span></div>
<nav>
<button id="m-auto" onclick="act('auto')">Otomatis</button>
<button id="m-silent" onclick="act('silent')">Senyap</button>
<button id="m-test" onclick="act('test')">Uji</button>
</nav></div>
<footer>Semua data berasal dari pembacaan sensor perangkat. Enroll: POST text/plain ke / dengan badan &lt;token&gt;</footer>
<script>
 const $ = (id) => document.getElementById(id);
 function paint(s) {
  const on = !!s.alarm;
  const fault = !!s.sensor_fault;
  $('state').textContent = on ? 'AIR TINGGI!' : (fault ? 'SENSOR?' : 'AMAN');
  $('state').className = 'state ' + (fault ? 'fault' : (on ? 'on' : 'off'));
  $('raw').textContent = s.sensor_raw + ' / ' + s.sensor_on + '-' + s.sensor_off;
  $('volts').textContent = Number(s.sensor_v).toFixed(2) + ' V';
  $('out').textContent = (s.led ? 'merah' : 'hijau') + ' / ' + (s.buzzer ? 'bunyi' : 'senyap');
  $('devices').textContent = (s.lcd ? 'ada' : 'tidak ada') + ' / ' + s.i2c_devices + ' perangkat';
  $('mode').textContent = s.mode;
  for (const m of ['auto','silent','test']) $('m-' + m).setAttribute('aria-pressed', String(s.mode === m));
 }
 function act(mode, retried) {
  fetch('/api/override', {method: 'POST', headers: {'Content-Type': 'application/x-www-form-urlencoded'}, body: 'mode=' + encodeURIComponent(mode)}).then((r) => {
   if (r.status === 429 && !retried) { setTimeout(() => act(mode, true), 350); return false; }
   return r.ok;
  }).then((ok) => { if (ok) poll(); }).catch(() => {});
 }
 function poll() { fetch('/api/status').then((r) => r.json()).then(paint).catch(() => {}); }
 poll(); setInterval(poll, 1000);
</script></body></html>)slx";

// Halaman riwayat sengaja ditempatkan SETELAH INDEX_HTML: CI mengukur raw
// literal pertama sebagai dashboard. Tidak ada CDN; semua data dari perangkat.
static const char CHART_HTML[] PROGMEM = R"slx(<!doctype html>
<html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Riwayat FLOODALERT</title>
<style>
:root{color-scheme:dark;background:#0c1015;color:#e8edf2;font:14px system-ui,sans-serif}
body{max-width:620px;margin:36px auto;padding:0 18px}
h1{font-size:20px;margin:0 0 4px}
p.sub{color:#93a1af;margin:0 0 18px;font-size:12px}
.card{background:#161d25;border:1px solid #26313d;border-radius:12px;padding:16px;margin-bottom:14px}
.row{display:flex;justify-content:space-between;padding:6px 0;font-size:13px}
.row span:last-child{color:#9fb0c0}
.bar{height:9px;background:#1d2833;border-radius:9px;overflow:hidden;margin:6px 0 12px}
.bar i{display:block;height:100%;background:#2d6cdf;border-radius:9px}
.hot{background:#ff6b6b}
.fault{color:#ffc857}
table{width:100%;border-collapse:collapse;font-size:12px}
th,td{text-align:left;padding:5px 4px;border-bottom:1px solid #26313d}
th{color:#93a1af;font-weight:500}
a{color:#7aa7ff;font-size:12px}
</style></head><body>
<h1>Riwayat sensor</h1>
<p class="sub">Riwayat pembacaan ADC dan tegangan dari perangkat. Tidak ada pengukuran daya atau energi.</p>
<div class="card">
<div class="row"><span>Kadar sensor</span><span id="raw">-</span></div>
<div class="bar"><i id="rawbar"></i></div>
<div class="row"><span>Kondisi</span><span id="state">-</span></div>
<div class="row"><span>Mode</span><span id="mode">-</span></div>
</div>
<div class="card"><table><thead><tr><th>Waktu (s)</th><th>ADC</th><th>Tegangan (V)</th><th>Air</th></tr></thead>
<tbody id="rows"><tr><td colspan="4">Memuat&hellip;</td></tr></tbody></table></div>
<a href="/">Kembali ke dashboard</a>
<script>
 const $ = (id) => document.getElementById(id);
 function row(t, raw, v, wet) {
  const tr = document.createElement('tr');
  for (const cell of [t, raw, Number(v).toFixed(2), wet ? 'tinggi' : 'normal']) {
   const td = document.createElement('td');
   td.textContent = cell;
   tr.appendChild(td);
  }
  return tr;
 }
 function draw(s, h) {
  $('raw').textContent = s.sensor_raw + ' / ' + s.sensor_on + '-' + s.sensor_off;
  const pct = Math.max(0, Math.min(100, 100 * s.sensor_raw / Math.max(1, s.sensor_on)));
  $('rawbar').style.width = pct + '%';
  const fault = !!s.sensor_fault;
  $('rawbar').className = fault ? 'fault' : (s.alarm ? 'hot' : '');
  $('state').className = fault ? 'fault' : '';
  $('state').textContent = s.alarm ? 'AIR TINGGI!' : (fault ? 'SENSOR?' : 'AMAN');
  $('mode').textContent = s.mode;
  const body = $('rows');
  body.textContent = '';
  if (!h.length) { body.appendChild(row('-', 0, 0, false)); return; }
  for (const x of h) body.appendChild(row(x.t, x.raw, x.v, x.wet));
 }
 function load() {
  Promise.all([fetch('/api/status').then((r) => r.json()),
               fetch('/api/history').then((r) => r.json())])
   .then((v) => draw(v[0], v[1])).catch(() => {});
 }
 load(); setInterval(load, 2000);
</script></body></html>)slx";
