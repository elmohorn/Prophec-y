"""Offline listening aid. Only private reference clips and local 0-second runs."""
import base64
from hashlib import sha256
import json
from pathlib import Path
import sys
import numpy as np
from son01_ab import wav,decode,rms
from son01_identity import read,CAL,SR

def build(folder,target):
    hashes=json.loads((CAL/'recovered_asset_hashes_v019.json').read_text())
    ranked=read(CAL/'son01/identity/ranking.csv')
    clips=[]
    for c in read(CAL/'recovered_reference_suite_v019.csv'):
        key=c['case_id']
        path=CAL/c['reference']
        if sha256(path.read_bytes()).hexdigest()!=hashes[path.name]:
            raise ValueError(path)
        ref=decode(path)
        group=[r for r in ranked if r['case']==key and r['shift']=='0']
        idx=next(i for i,r in enumerate(group) if r['program']==c['program'])
        labels=[]
        signals=[ref]
        for i in (idx,0 if idx else 1):
            r=group[i]
            labels.append(r['program'].zfill(3)+' · '+r['name'])
            start=round(float(c['candidate_start_s'])*SR)
            src=folder/f"{key}_{r['program']}_0_0.wav"
            signals.append(decode(src)[start:start+len(ref)])
        x=np.stack(signals)
        fade=np.linspace(0,1,240)[None,:,None]
        x[:,:240]*=fade
        x[:,-240:]*=fade[:,::-1]
        for y in x:
            y/=rms(y)
        x*=min(.1,.87/np.max(np.abs(x)))
        if not np.isfinite(x).all() or np.ptp([20*np.log10(rms(y)) for y in x])>.01:
            raise ValueError(key)
        clips.append([key,labels,*map(wav,x)])
    html=Path(__file__).with_name('son01_player.html').read_text().split('<main>')[0]
    if len(sys.argv)==4:
        fonts=Path(sys.argv[3])
        font=base64.b64encode((fonts/'Inter_400Regular.ttf').read_bytes()).decode()
        license_text=(fonts/'OFL.txt').read_text()
        html=html.replace('<style>', '<!--'+license_text+'--><style>@font-face{font-family:Inter;src:url(data:font/ttf;base64,'+font+')}')
    html+="""
<style>section button{font-size:18px}#ref{color:#97dafa}#result{white-space:pre-line}nav button{font-size:13px}</style>
<main><header><b>PROPHEC-Y</b> SON–01</header>
<article><h1>Auditoría de referencias</h1>
<p>Elige un recorte. Escucha REF y luego A y B. Ambos programas tocan el mismo MIDI en Prophec-Y. ¿Cuál se parece más al original?</p>
<nav></nav><aside><small id="info"></small><p id="result"></p><progress max="1" value="0"></progress></aside>
<section><button id="ref">REF</button><button id="a">A</button><button id="b">B</button><button id="stop">Stop</button></section>
<p>Cada escucha empieza desde el comienzo. El orden A/B cambia al reabrir el archivo.</p>
<button id="reveal"></button></article>
<p>Los números identifican recortes. Ningún programa ha sido confirmado en la fuente completa. El candidato alternativo es el vecino con menor error espectral mediano en la octava reconstruida.</p>
<small>48 kHz · Estéreo · RMS igualado</small></main>
<script>
const pairs=DATA,q=s=>document.querySelector(s),flip=pairs.map(()=>Math.random()<.5?0:1),shown=new Set();
let player,index=2;
function stop(){if(player)player.pause();player=null;q('progress').value=0;document.querySelectorAll('section button').forEach(b=>b.classList.remove('on'))}
function play(n){
 stop();const p=new Audio(pairs[index][n===2?2:3+(flip[index]^n)]);player=p;
 q(n===2?'#ref':n?'#b':'#a').classList.add('on');
 p.ontimeupdate=()=>{if(p===player&&p.duration)q('progress').value=p.currentTime/p.duration};
 p.onended=()=>{if(p===player)stop()};
 p.play().catch(()=>{if(p===player)q('#result').textContent='Abre el archivo en un navegador con audio habilitado.'});
}
function display(){
 const [key,names]=pairs[index], f=flip[index];
 q('#info').textContent='REFERENCIA '+key;
 q('#result').textContent=shown.has(index)?'A   '+names[f]+'\\nB   '+names[1-f]+'\\nEtiqueta previa     '+(f?'B':'A'):'Identidades ocultas';
 q('#reveal').textContent=shown.has(index)?'Ocultar programas':'Revelar programas';
 [...q('nav').children].forEach((b,k)=>b.classList.toggle('on',k===index));
}
pairs.forEach(([key],k)=>{const b=document.createElement('button');b.textContent=key.slice(2);b.onclick=()=>{stop();index=k;display()};q('nav').append(b)});
q('#ref').onclick=()=>play(2);q('#a').onclick=()=>play(0);q('#b').onclick=()=>play(1);
q('#stop').onclick=stop;q('#reveal').onclick=()=>{if(shown.has(index))shown.delete(index);else shown.add(index);display()};display()
</script></html>
""".replace('DATA',json.dumps(clips))
    target.write_text(html)

if __name__=='__main__':
    build(Path(sys.argv[1]),Path(sys.argv[2]))
