"""Generate a self-contained Spanish listening report from the measured files."""
import base64
import csv
import io
import json
import sys
import wave
from pathlib import Path
import numpy as np

root, dest = map(Path, sys.argv[1:3])
rows = []
for path in sorted(Path(sys.argv[3] if len(sys.argv)>3 else 'calibration/dsp20').glob('*_[01].csv')):
    with path.open() as f:
        rows.extend(csv.DictReader(f))
assert len(rows) == 1540
samples = []
for key, label in [('factory_88_1','Boa Bass'), ('factory_215_0','Distorted Tri Lead'),
                   ('omom_267_1','Steam Engine Arp SH'), ('omom_31_1','MW HP Trip CM')]:
    x = np.fromfile(root/(key+'.raw'), '<f4').reshape(-1, 2).astype(float)
    x[-480:] *= np.linspace(1., 0., 480)[:, None]
    y = np.concatenate([x, np.zeros((24000, 2)), np.repeat(x.mean(axis=1, keepdims=True), 2, axis=1)])
    buf = io.BytesIO()
    with wave.open(buf, 'wb') as w:
        w.setparams((2, 2, 48000, 0, 'NONE', ''))
        w.writeframes(np.rint(y*22000/abs(y).max()).astype('<i2').tobytes())
    samples.append(f'<option value="{key}">{label} · {"A" if key.endswith("0") else "B"}</option>')
    samples.append(base64.b64encode(buf.getvalue()).decode())
page = """<!DOCTYPE html><html lang="es"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Prophec-Y · DSP-20</title>
<style>
*{box-sizing:border-box}body{background:#101215;color:#edeff3;font:15px/1.45 system-ui;margin:0}
main{max-width:1120px;margin:auto;padding:24px 16px 50px}header,section,footer{border-top:1px solid #42454a;padding:18px 0}
header{border-top:3px solid #f66461}small,b{color:#ff8077;font-weight:650;letter-spacing:.06em}
h1{font-size:clamp(29px,5vw,48px);margin:8px 0;letter-spacing:-.045em}
h2{font-size:20px;margin:0 0 10px}p,footer{color:#b6c0ce}p{margin:6px 0 14px;max-width:860px}
.cards,.tools{display:flex;gap:10px;flex-wrap:wrap}.cards div{flex:1 1 130px;padding:14px;background:#20242b;border-radius:6px;color:#ccd3dc}
strong{display:block;font-size:26px;font-weight:600;color:white}
input,select{min-width:0;background:#23272e;color:#fff;border:1px solid #474f5b;border-radius:5px;padding:10px;font:inherit;max-width:100%}
input{flex:1 1 230px}audio{width:100%;max-width:540px;height:44px} .tools{align-items:center}
#box{max-height:60vh;overflow:auto;margin-top:10px}table{width:100%;border-collapse:collapse;white-space:nowrap;font:14px/1.6 ui-monospace,monospace}
td,th{text-align:right;padding:9px 10px;border-bottom:1px solid #30353c}th{position:sticky;top:0;background:#272b32;color:#bfcbd8}
td:first-child,th:first-child{text-align:left;position:sticky;left:0;background:#191d23;max-width:42vw;overflow:hidden;text-overflow:ellipsis}
th:first-child{z-index:2;background:#272b32}td:first-child{font:14px system-ui}tr:hover td{background:#29323c}
mark{background:#512e30;color:#ffccc4;border-radius:4px;padding:2px 4px}
#count{display:block;margin-top:12px;color:#a6cbd6}
</style><main><header><small>PROPHEC-Y　 /　 DSP-20　 /　 21 DIC 2026</small>
<h1>Auditoría del motor de sonido</h1>
<p>770 programas · 1.540 tomas · 48 kHz · 2× · Master −29 dB</p>
<div class="cards"><div><strong>−5,42</strong>Pico máx. dBTP</div><div><strong>0</strong>Tomas con recorte</div>
<div><strong>16</strong>Presets de nivel bajo</div><div><strong>5</strong>Presets con pérdida en mono superior a 6 dB</div></div></header>
<section><h2>Escucha en estéreo y mono</h2>
<p>Primero estéreo. A los 3,5 s, la misma toma en mono con idéntica ganancia. Cada par se amplificó por separado para facilitar la escucha.</p>
<div class="tools"><select aria-label="Ejemplo de audio" id="example">OPTIONS</select><audio controls preload="metadata" id="player"></audio></div>
<p>Boa Bass pierde 10,33 dB en mono. En Steam Engine Arp SH se detectaron transitorios que conviene revisar. MW HP Trip CM genera señal débil.</p></section>
<section><h2>Resultados por toma</h2>
<p>A · Seis notas escalonadas y pedal, rueda abajo. B · Nota sola, acorde y séptima nota, rueda arriba. Cambian tanto la ejecución como la rueda.</p>
<div class="tools"><input id="query" aria-label="Buscar" placeholder="Buscar nombre o banco y número">
<select id="filter" aria-label="Filtrar"><option>Todas las tomas</option><option>Nivel bajo</option><option>Pérdida en mono</option><option>Desequilibrio L/R</option><option>Transitorios</option><option>Distorsión activa</option></select>
<select id="sort" aria-label="Ordenar"><option>Orden por nombre</option><option>Menor RMS</option><option>Mayor pico</option><option>Mayor pérdida en mono</option><option>Mayor CPU P95</option><option>Más transitorios</option></select></div>
<span id="count" aria-live="polite"></span>
<div id="box"><table><thead><tr><th>Preset</th><th>Banco</th><th>Toma</th><th>RMS</th><th>dBTP</th><th>Mono Δ</th><th>L/R Δ</th><th>Trans.</th><th>CPU P95</th></tr></thead><tbody id="rows"></tbody></table></div></section>
<footer>RMS en dBFS y pico estimado a 4×. Se destacan RMS inferior a −60 dBFS, pérdida mono mayor de 6 dB y diferencias entre canales mayores de 6 dB. Trans. cuenta cambios rápidos de la forma de onda, incluidos ataques musicales. Un evento por sí solo no confirma un clic audible. CPU P95 indica el porcentaje del tiempo disponible por bloque de 256 muestras en esta prueba Linux en paralelo. No predice el rendimiento de tu DAW.</footer></main>
<script>
const $=id=>document.getElementById(id), data=DATASET, clips=CLIPS;
function playCase(){$('player').src='data:audio/wav;base64,'+clips[$('example').selectedIndex]}
$('example').onchange=playCase;playCase();
const filters=[r=>true,r=>+r.rms< -60,r=>+r.mono< -6,r=>Math.abs(+r.lr)>6,r=>+r.edges>0,r=>+r.distortion>0];
const keys=['','rms','tp4','mono','cpu95','edges'];
function update(){
 const q=$('query').value.trim().toLowerCase().replaceAll(' ','_'),s=$('sort').selectedIndex,k=keys[s];
 const list=data.filter(r=>filters[$('filter').selectedIndex](r)&&(r.name.toLowerCase().replaceAll(' ','_').includes(q)||r.id.includes(q)));
 list.sort((a,b)=>s?(a[k]-b[k])*([1,3].includes(s)?1:-1):a.name.localeCompare(b.name));
 const body=$('rows');body.replaceChildren();$('box').scrollTop=0;
 $('count').textContent=list.length+' tomas · '+new Set(list.map(r=>r.id)).size+' presets';
 for(const r of list){const tr=body.insertRow();
 const values=[r.name,r.id,+r.gesture?'B':'A',...['rms','tp4','mono','lr'].map(k=>(+r[k]).toFixed(2)),r.edges,(+r.cpu95).toFixed(1)+'%'];
 values.forEach((v,i)=>{const cell=tr.insertCell();const el=(i===3&&r.rms< -60||i===5&&r.mono< -6||i===6&&Math.abs(r.lr)>6)?cell.appendChild(document.createElement('mark')):cell;el.textContent=v;cell.title=v})}}
for(const id of ['query','sort','filter'])$(id).oninput=update;update()
</script></html>"""
dest.write_text(page.replace('OPTIONS',''.join(samples[::2])).replace('DATASET',json.dumps(rows).replace('</','<\\/')).replace('CLIPS',json.dumps(samples[1::2])), encoding='utf8')
