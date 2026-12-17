"""Generate private RA024 reference plus two blind candidates per interpretation."""
from pathlib import Path
import base64
import hashlib
import json
import sys
import numpy as np
from son01_ab import wav, decode, rms

def build(work, target):
    path=Path('reference_private/online/024_reference.wav')
    expected=json.loads(Path('calibration/recovered_asset_hashes_v019.json').read_text())
    if hashlib.sha256(path.read_bytes()).hexdigest()!=expected[path.name]:
        raise ValueError(path)
    ref=decode(path)
    names=['earlier_neighbor23','earlier','edge_023','edge_024','held_023','held_024']
    clips=np.stack([ref]+[decode(work/(name+'_0.wav'))[:len(ref)] for name in names])
    fade=np.linspace(0,1,240)[None,:,None]
    clips[:,:240]*=fade
    clips[:,-240:]*=fade[:,::-1]
    for clip in clips:
        clip/=rms(clip)
    clips*=min(.1,.87/np.max(np.abs(clips)))
    if not np.isfinite(clips).all() or np.ptp([20*np.log10(rms(clip)) for clip in clips])>.01:
        raise ValueError('Levels')
    base=Path(__file__).with_name('son01_player.html').read_text()
    html=base[:base.index('<main>')].replace('SON-01','RA024')
    if len(sys.argv)==4:
        fonts=Path(sys.argv[3])
        font=base64.b64encode((fonts/'Inter_400Regular.ttf').read_bytes()).decode()
        license_text=(fonts/'OFL.txt').read_text()
        html=html.replace('<style>', '<!--'+license_text+'--><style>@font-face{font-family:Inter;src:url(data:font/ttf;base64,'+font+')}')
    html+="""
<style>section button{font-size:19px}#ref{color:#97dafa}nav button{font-size:13px}#result{white-space:pre-line}</style>
<main><header><b>PROPHEC-Y</b> SON–01</header>
<article><small>RA024 &nbsp; / &nbsp; IDENTIDAD DEL PRESET</small>
<h1>¿Cuál se parece más?</h1>
<p>Escucha REF, la grabación original. Compara con A y B, dos programas distintos de Prophec-Y que tocan las mismas notas.</p>
<nav><button>3 notas</button><button>5 notas</button><button>Ligadas</button></nav>
<aside><small id="info"></small><p id="desc"></p><div id="result"></div><progress max="1" value="0"></progress></aside>
<section><button id="ref">REF</button><button id="a">A</button><button id="b">B</button><button id="stop">Stop</button></section>
<p>Cada botón reproduce desde el comienzo. El orden de A y B se conserva al cambiar la interpretación.</p>
<button id="reveal">Revelar programas</button></article>
<p>Estéreo · 48 kHz · RMS igualado<br>La etiqueta original está en revisión. La similitud auditiva por sí sola no confirma el programa de origen.</p></main>
<script>
const audio=DATA, q=s=>document.querySelector(s), flip=Math.random()<.5?0:1;
let player,index=0,shown=false;
""" .replace('DATA',json.dumps(list(map(wav,clips))))
    html+=base[base.index('function stop()'):base.index('function display()')].replace(
        'pairs[index][3+(order[index]^n)]','audio[n===2?0:1+2*index+(flip^n)]').replace(
        "q(n?'#b':'#a')","q(n===2?'#ref':n?'#b':'#a')")
    html+="""
function display(){
 q('#info').textContent='TOMA 0'+(index+1)+' / 03';
 q('#desc').textContent=['Mi♭, fa y sol con los cambios adelantados.','Añade do al inicio y mi♭ al final.','Las cinco notas se superponen.'][index];
 const names=['023 · TwinCity Kitty','024 · Solid Bass'];
 q('#result').textContent=shown?'A    '+names[flip]+'\\nB    '+names[1-flip]:'Identidades ocultas';
 q('#reveal').textContent=shown?'Ocultar programas':'Revelar programas';
 [...q('nav').children].forEach((b,k)=>b.classList.toggle('on',k===index));
}
[...q('nav').children].forEach((b,k)=>b.onclick=()=>{stop();index=k;display()});
q('#ref').onclick=()=>play(2);q('#a').onclick=()=>play(0);q('#b').onclick=()=>play(1);
q('#stop').onclick=stop;q('#reveal').onclick=()=>{shown=!shown;display()};display()
</script></html>
"""
    target.write_text(html.replace('Mi♭','Mib').replace('mi♭','mib'))

if __name__=='__main__':
    build(Path(sys.argv[1]),Path(sys.argv[2]))
