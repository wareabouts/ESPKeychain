"""Rebuild firmware/Benchmarks.html from the recorded on-device timing summaries."""
import base64
import csv
import json
import math
from pathlib import Path
from projection import fit

FIRMWARE = Path(__file__).resolve().parents[1] / "firmware"
FIELDS = "run group case unit n mean p50 p95 p99 max bytes spans over16 over33".split()
GROUPS = {"display", "cpu", "sensor", "game", "logic", "transfer", "menu"}


def load(source):
    rows = []
    with source.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        if set(reader.fieldnames or ()) != set(FIELDS):
            raise ValueError(f"Expected CSV columns {', '.join(FIELDS)} in {source}")
        for item in reader:
            try:
                row = {key: item[key].strip() for key in FIELDS}
                if row["group"] not in GROUPS or not row["case"] or not row["run"]:
                    raise ValueError("Missing or unknown group, case or run")
                if row["unit"] != ("ns" if row["group"] == "cpu" else "us"):
                    raise ValueError("Use ns for cpu and us for everything else")
                for key in FIELDS[4:]:
                    value = float(row[key])
                    if value < 0 or not math.isfinite(value):
                        raise ValueError(f"Invalid {key}")
                    row[key] = value
                if not 0 <= row["over33"] <= row["over16"] <= row["n"]:
                    raise ValueError("Check the sample and over-budget counts")
            except (AttributeError, ValueError) as error:
                raise ValueError(f"{source}, line {reader.line_num} — {error}") from error
            rows.append(row)
    if not rows:
        raise ValueError(f"Add a measurement row to {source} before building the report")
    return rows


PAGE = r'''<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESPKeychain · Performance notebook</title>
<style>
:root{--ink:#113534;--teal:#006f62;--paper:#f8f8f3;--line:#cbd8d1;--soft:#e4ece5;--dim:#486360;--rust:#ae4824;
font:16px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;color:var(--ink);background:var(--paper);font-variant-numeric:tabular-nums}
*{box-sizing:border-box}body{margin:0}main,header,footer{width:min(1080px,92vw);margin:auto}
header,footer,.filters,nav,.split,.metrics,.panel{display:flex;align-items:center;gap:1rem;flex-wrap:wrap}
header,footer,.filters,.split,.panel{justify-content:space-between}
header,footer{padding:1.15rem 0;font-size:.9rem}header{border-bottom:1px solid var(--line)}a{color:var(--teal);text-underline-offset:.24em}
h1,h2,p{margin:0}h1{font-size:clamp(2.55rem,7vw,4.45rem);letter-spacing:-.055em;line-height:1.08;margin:.65rem 0 1rem}
h2{font-size:clamp(1.45rem,4vw,1.9rem);line-height:1.2;letter-spacing:-.032em;margin:.35rem 0}
p{max-width:76ch;color:var(--dim)}.hero{padding:clamp(2rem,6vw,4rem) 0 1.75rem}.hero p{font-size:1.08rem}
.kicker,small,th,.notes,.num,output,.tag{font:600 .77rem/1.45 ui-monospace,"SFMono-Regular",Consolas,monospace}
.kicker,small{letter-spacing:.08em;text-transform:uppercase;color:var(--teal)}header b{font-size:1.08rem;letter-spacing:-.035em}
.mark{display:inline-block;width:12px;height:12px;margin:0 18px 0 2px;background:var(--teal);box-shadow:5px 4px 0 var(--paper),7px 6px 0 var(--teal)}
.filters{border-block:1px solid var(--line);padding:.7rem 0;background:var(--paper);position:sticky;top:0;z-index:2}
fieldset{display:flex;gap:.2rem;border:none;margin:0;padding:0;align-items:center;flex-wrap:wrap}
legend{float:left;padding:.25rem .5rem .25rem 0;color:var(--dim);font-size:.85rem}
button{font:inherit;color:inherit;cursor:pointer;border:1px solid var(--line);border-radius:.42rem;background:transparent;padding:.3rem .72rem;font-size:.9rem}
button:hover{background:var(--soft)}button[aria-pressed=true]{background:var(--ink);border-color:var(--ink);color:white}
:focus-visible{outline:3px solid #dd8038;outline-offset:3px}.notes{color:var(--dim);font-weight:400;font-size:.77rem;margin:.65rem 0}
.metrics{align-items:stretch;gap:0;padding:1.4rem 0 .6rem}.metrics div{flex:1;min-width:140px;padding:.3rem 1.2rem;border-left:1px solid var(--line)}
.metrics div:first-child{padding-left:0;border-left:none}.metrics b{display:block;font-size:clamp(1.6rem,4vw,2.35rem);line-height:1.25;letter-spacing:-.045em}
.metrics span{font-size:.84rem;color:var(--dim)}section{margin:1.5rem 0 2.8rem;scroll-margin:6rem}
.tag{color:var(--dim);font-weight:400}.chart{margin-top:1rem;width:100%;border-collapse:collapse;table-layout:fixed}
th,td{text-align:right;vertical-align:middle;padding:.65rem .2rem;border-bottom:1px solid var(--line)}
th:first-child,td:first-child{text-align:left;width:25%;padding-left:0;overflow-wrap:anywhere}
th{color:var(--dim);font-weight:500;font-size:.76rem}td{font-size:.91rem}td:first-child{font-weight:550}
th:nth-child(2){width:35%}.chart:not(.extra) th:nth-child(2){width:49%}
th:nth-child(3){width:13%}th:last-child{width:8%}.num{font-size:.88rem}tbody tr:hover{background:#ecf1ea}
.track{height:12px;position:relative;background:var(--soft)}.track span{display:block;height:100%;background:var(--teal)}
.track i{position:absolute;top:-3px;bottom:-3px;width:0;border-left:2px solid var(--rust)}
.track i+ i{border-left-style:dotted}.key{display:inline-block;height:11px;margin:0 .28rem -.06rem .45rem;border-left:2px solid var(--rust)}
.key:nth-of-type(2){border-left-style:dotted}.muted{color:var(--dim);font-size:.84rem}
.panel{color:white;background:var(--ink);border-radius:1rem;padding:clamp(1.2rem,4vw,2.35rem);gap:2rem;scroll-margin:7rem}
.panel small,.panel output{color:#a3f4d6}.panel p{font-size:.93rem;color:#dce9e4}.panel>div{flex:1 1 320px}
svg{width:136px;display:block;outline:1px solid #a3f4d67a;outline-offset:3px;margin:4px}
.panel label{display:block;margin-top:1rem;font-size:.9rem}.panel input{width:100%;margin:.3rem 0 0;accent-color:#9df3d1;cursor:pointer}
.panel output{float:right;font-size:.9rem}.panel strong{font-size:1.9rem;letter-spacing:-.035em;display:block;color:#a3f4d6}
.panel .split{margin-top:1rem;gap:1rem;justify-content:start}.panel .result{flex:1;min-width:127px}
.hero{display:flex;align-items:center;justify-content:space-between;gap:2rem}.hero img{display:block;background:var(--ink);image-rendering:pixelated;width:138px;max-width:100%;border-radius:1rem;padding:6px}
.hero figure{margin:0;text-align:center;flex:none}.hero figcaption{font-size:.78rem;color:var(--dim);margin-top:.5rem}
.track span{min-width:1px}
footer{border-top:1px solid var(--line);padding-bottom:3rem}
@media screen and (max-width:760px){
 .hero figure{display:none}
 .filters{gap:.4rem;position:static}button{padding:.35rem .52rem}header,footer{gap:.55rem}nav{gap:.75rem}
 .metrics div,.metrics div:first-child{padding:.25rem .75rem .25rem 0;border-left:none}.metrics div{flex:1 1 50%}
 th:nth-child(2),td:nth-child(2){display:none}th:first-child{width:43%}.extra th:first-child{width:34%}
 th:nth-child(3),.extra th:nth-child(3){width:20%}th:last-child{width:12%}td,th,.num{font-size:.77rem;padding:.5rem .1rem}
 td:first-child:after{display:block;content:"";margin-top:.33rem;background:linear-gradient(to right,var(--teal) var(--p),var(--soft) var(--p));height:4px}
 .panel svg{width:102px}.panel .split{gap:.7rem}.panel strong{font-size:1.45rem}
}
@media print{
 @page{margin:12mm}:root{font-size:11px;background:white;print-color-adjust:exact;-webkit-print-color-adjust:exact}
 main,header,footer{width:100%}.filters{position:static}.hero{padding:1rem 0}h1{font-size:3rem}
 section,.panel,tr{break-inside:avoid}.panel{display:block;background:white;color:var(--ink);padding:0}
 .panel p,.panel small,.panel output,.panel strong{color:var(--ink)}.panel label{max-width:32rem}
 .panel svg{width:76px}.panel input,button[aria-pressed=false],nav{display:none}section{margin:1rem 0 1.6rem}
}
</style>
<header><b><i class="mark"></i>ESPKeychain</b><nav><a href="#display">Screen</a><a href="#cpu">Processor</a><a href="#wire">Pixel calculator</a><a href="Benchmarks.md">Test notes</a><a href="benchmarks/measurements.csv">Raw CSV</a></nav></header>
<main>
<div class="hero"><div><div class="kicker">XIAO ESP32-C6 &nbsp; / &nbsp; SH1107 OLED &nbsp; / &nbsp; GY-521</div>
<h1>How fast can it draw?</h1>
<p>At 60 updates per second, the whole game has 16.67 ms to read the tilt, move the world and send the pixels. Compare three recorded runs on this keychain with scripted tilt and real OLED writes.</p></div>
<figure><img src="data:image/png;base64,__PREVIEW__" alt="Sand moving between two corners"><figcaption>Simulated preview</figcaption></figure></div>
<noscript>Enable JavaScript for the charts or <a href="Benchmarks.md">open the written results</a>.</noscript>
<div class="filters"><fieldset id="runs"><legend>Run</legend></fieldset><fieldset id="stats"><legend>Timing</legend></fieldset></div>
<p class="notes" id="explain"></p>
<div class="metrics" id="summary" aria-live="polite"></div>
<div id="top"></div>
<div class="panel" id="wire">
<div><small>Frame budget &nbsp; / &nbsp; I²C at 400 kHz</small><h2>How much can you redraw?</h2>
<p>One page covers eight pixel rows. Model a rectangle aligned to a page boundary, with one write per page.</p>
<label>Columns <output id="w" for="columns"></output><input type="range" min="1" max="128" value="128" id="columns"></label>
<label>Pages <output id="h" for="pages"></output><input type="range" min="1" max="16" value="4" id="pages"></label></div>
<div><div class="split">
<svg viewBox="0 0 128 128" aria-label="Selected update area on the display" role="img">
<defs><pattern id="grid" width="8" height="8" patternUnits="userSpaceOnUse"><path d="M0 8 H8 V0" stroke="#47736c" fill="none"/></pattern></defs>
<rect id="area" fill="#a3f4d6"/><rect width="128" height="128" fill="url(#grid)"/></svg>
<div class="result" id="cost" aria-live="polite"></div></div>
<p style="margin-top:1.15rem">Each page adds eight bytes for addressing and commands. The estimate uses a fit to all three hardware runs. The remaining budget must cover the sensor, game and scheduler.</p></div>
</div>
<div id="rest"></div>
<section id="sprites">
<div class="split"><h2>How many balls at once?</h2><span class="tag">Model · 480 frames per count</span></div>
<p>The desktop replay moves 8-pixel discs diagonally across a fixed background. We counted writes with the real driver, then applied the measured cost per byte and per write. These display estimates exclude game logic, sensing and scheduling.</p>
<table class="chart"><thead><tr><th>Balls</th><th><i class="key"></i>60 fps <i class="key"></i>30 fps</th><th>Mean ms</th><th>P95 ms</th><th>Max ms</th></tr></thead><tbody id="estimates"></tbody></table>
<p class="notes">Bars show the estimated 95th percentile. <a href="benchmarks/sprites.csv">Download the projections</a></p></section>
</main>
<footer><span>Timings measured on this device.</span><nav><a href="Hardware-limits.md">Hardware limits</a><a href="Benchmarks.md">Method &amp; results</a><a href="#">Back to top ↑</a></nav></footer>
<script>
const rows = __DATA__;
const [setup,perByte,perSpan] = __COEFFICIENTS__;
for (const r of rows) {
  if (r.group==='cpu' && r.case.startsWith('Sand ')) {
    r.group='catchup';
    for (const metric of ['mean','p50','p95','p99','max']) r[metric]/=1000;
  }
}
const $ = id => document.getElementById(id);
const fmt = (v,places=0) => v.toLocaleString('en-US',{maximumFractionDigits:places});
const esc = s => s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
const ms = v => fmt(v/1000, v<100 ? 4 : v<1000 ? 3 : 2);
const stats = {mean:'Mean',p50:'P50',p95:'P95',p99:'P99',max:'Max'};
const groups = {
  game:['Game cadence','Intervals between completed pixel writes. The rate under each name uses the mean interval. Slow motion and still images can stretch the gap, even with time to spare. These rates describe writes, not optical refresh.'],
  logic:['Game logic and drawing','Processor time spent preparing a changed frame. Each component has its own sample distribution, so adding percentiles can misstate the total.'],
  transfer:['Sending the frame','OLED driver time for each changed frame in the same replays. Bytes and writes are averages across the run.'],
  display:['Display patterns','Synthetic writes to the real display memory with the panel dark. Bytes include addressing and commands. Writes count pixel spans. The physical scan rate is separate.'],
  menu:['Menu redraws','Isolated interface updates. Button timing and the delay before recognizing a hold are separate.'],
  sensor:['Tilt sensor','Time for a six-byte accelerometer read. Sampling frequency and the sensor’s internal filtering also affect response.'],
  cpu:['Processor kernels','Nanoseconds per iteration in the tested loops. Use these to compare operations in this build. A loop can involve several machine instructions.'],
  catchup:['Sand catch-up cost','Processor time to simulate 8–64 ms of motion and draw once with all 1,024 grains. No display writes are included.']
};
const runs = [...new Set(rows.map(r=>r.run))];
let run = runs[0], stat = 'p95';
function controls(id,entries,changed){
  for(const [key,title] of entries){
    const el = document.createElement('button');
    el.textContent = title; el.value = key; el.onclick = ()=>{changed(key); render()};
    $(id).append(el);
  }
}
controls('runs',runs.map(r=>[r,r]),key=>run=key);
controls('stats',Object.entries(stats),key=>stat=key);
function chart(group,data){
  const [title,note] = groups[group], cpu = group==='cpu', game = group==='game';
  const wire = !game && data.some(r=>r.bytes || r.spans);
  const peak = Math.max(...data.map(r=>r[stat]),1);
  const scale = !cpu && peak>=10000 ? Math.max(peak,35000) : peak;
  const guides = scale>=35000 && !cpu;
  const markers = guides ? [60,30].map(f=>`<i style="left:${1e8/f/scale}%"></i>`).join('') : '';
  const extra = game ? '<th>&gt;16.67 ms</th><th>&gt;33.33 ms</th>' : wire ? '<th>Bytes</th><th>Writes</th>' : '';
  const part = data.map(r=>{
    const cells = game ? [r.over16,r.over33].map(n=>fmt(n*100/r.n,1)+'%') : wire ? [fmt(r.bytes,1),fmt(r.spans,1)] : [];
    const rate=game && r.mean>0 ? `<br><span class="muted">${fmt(1e6/r.mean,1)} changes/s</span>` : '';
    return `<tr style="--p:${100*r[stat]/scale}%"><td>${esc(r.case)}${rate}</td><td><div class="track"><span style="width:var(--p)"></span>${markers}</div></td>
    <td class="num">${cpu?fmt(r[stat],2):ms(r[stat])}</td>${cells.map(v=>`<td>${v}</td>`).join('')}<td>${fmt(r.n)}</td></tr>`;
  }).join('');
  return `<section id="${group}"><div class="split"><h2>${title}</h2><span class="tag">Run ${esc(run)} / ${stats[stat]}</span></div>
    <p>${note}</p><table class="chart ${extra?'extra':''}" aria-label="${title}"><thead><tr><th>Test</th>
    <th>${guides?'<i class="key"></i>60 fps <i class="key"></i>30 fps':'Lower is faster'}</th>
    <th>${stats[stat]} ${cpu?'ns':'ms'}</th>${extra}<th>n</th></tr></thead><tbody>${part}</tbody></table></section>`;
}
function render(){
  for(const [id,value] of [['runs',run],['stats',stat]])
    for(const button of $(id).querySelectorAll('button')) button.setAttribute('aria-pressed',button.value===value);
  const data = rows.filter(r=>r.run===run && r.n);
  const hint = stat==='mean' ? 'Mean averages all observations.' : stat==='max' ? 'Max shows the slowest observation.' :
    `${stats[stat]} shows the time at or below which roughly ${stat.slice(1)}% of observations fell.`;
  const empty = rows.filter(r=>r.run===run && !r.n).map(r=>r.case);
  $('explain').textContent = hint+' Each chart has its own scale. n counts samples. Most scripted timings matched across runs.'+
    (empty.length ? ' No samples for '+empty.join(', ')+'. Try a different run.' : '');
  const full = data.find(r=>r.group==='display' && r.case==='Full screen');
  const sensor = data.find(r=>r.group==='sensor');
  const tile = (title,value,caption)=>`<div><small>${title}</small><b>${value}</b><span>${caption}</span></div>`;
  $('summary').innerHTML = (full ? tile('Full screen',ms(full[stat])+' ms',stats[stat]+' · one redraw')+
    (full.mean>0 ? tile('Redraw rate',fmt(1e6/full.mean,1)+'/s','From mean full write time') : '') : '')+
    (sensor ? tile('Tilt read',ms(sensor[stat])+' ms',stats[stat]+' · '+esc(sensor.case)) : '');
  for(const id of ['top','rest']){
    $(id).innerHTML=Object.keys(groups).filter(g=>(id==='top')===['game','logic','transfer','display'].includes(g))
      .map(g=>{const a=data.filter(r=>r.group===g);return a.length ? chart(g,a) : ''}).join('');
  }
}
function cost(){
  const x=+$('columns').value, y=+$('pages').value, bytes=(x+8)*y, time=bytes*9/400;
  const estimate=(setup+perByte*bytes+perSpan*y)/1000, spare=1000/60-estimate;
  $('area').setAttribute('width',x); $('area').setAttribute('height',y*8);
  $('w').textContent=x+' px'; $('h').textContent=y+' × 8 = '+8*y+' px';
  $('cost').innerHTML=`<small>${fmt(bytes)} bytes · estimate</small><strong>${estimate.toFixed(2)} ms</strong>
    <p>${time.toFixed(2)} ms on the wire at minimum</p><p>${Math.abs(spare).toFixed(2)} ms ${spare>=0?'left at':'over budget at'} 60 fps</p>`;
}
$('columns').oninput=$('pages').oninput=cost;
const discs=__DISCS__;
$('estimates').innerHTML=discs.map(([n,mean,p95,peak])=>
  `<tr style="--p:${100*p95/50}%"><td>${n}</td><td><div class="track"><span style="width:var(--p)"></span><i style="left:33.333%"></i><i style="left:66.667%"></i></div></td>
   <td>${fmt(mean,2)}</td><td class="num">${fmt(p95,2)}</td><td>${fmt(peak,2)}</td></tr>`).join('');
render();cost();
if (location.hostname === 'wareabouts.github.io') {
  for (const link of document.querySelectorAll('a[href$=".md"]')) {
    link.href = 'https://github.com/wareabouts/ESPKeychain/blob/main/' +
      new URL(link.href).pathname.split('/ESPKeychain/').pop();
  }
}
</script>
</html>'''


def main():
    rows = load(FIRMWARE / "benchmarks" / "measurements.csv")
    data = json.dumps(rows, ensure_ascii=False, separators=(",", ":")).replace("<", r"\u003c")
    body = PAGE.replace("__DATA__", data).replace("__COEFFICIENTS__",json.dumps(fit(rows)))
    preview = base64.b64encode((FIRMWARE / "Sand-corners.png").read_bytes()).decode()
    with (FIRMWARE / "benchmarks" / "sprites.csv").open() as source:
        discs = [[int(r[0]), *map(float,r[2:])] for r in list(csv.reader(source))[1:]]
    body = body.replace("__PREVIEW__", preview).replace("__DISCS__",json.dumps(discs))
    (FIRMWARE / "Benchmarks.html").write_text(body, encoding="utf-8")


if __name__ == "__main__":
    main()
