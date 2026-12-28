(() => {
  function mountAnalog(panel, bridge, backend) {
    const section = document.createElement('section');
    section.className = 'analog-behavior';
    const ticks = Array.from({length:21}, (_,i) => {
      const x = 32 + i*8;
      const y = 9 + (x-112)**2/650;
      return `<path d="M${x} ${y} l${(112-x)/55} ${i%5 ? 3 : 6}" stroke="${i<5?'#ec6552':'#d8d2bf'}"/>`;
    }).join('');
    section.innerHTML = `
      <style>
        .analog-behavior{flex:none;padding:5px 0 8px;border-block:1px solid #090a0b;box-shadow:inset 0 1px #ffffff16,0 1px #ffffff16}
        .analog-behavior .char-head{margin-bottom:4px}
        .analog-behavior .supply{display:block;width:100%;height:44px;border-radius:5px;background:linear-gradient(175deg,#181b20,#0b0c0e 60%,#19191a);box-shadow:inset 0 2px 5px #000,0 1px 1px #ffffff38;margin-bottom:10px}
        .analog-behavior .supply text{font:9px Panel,sans-serif;letter-spacing:1.6px;fill:#dbd6c8}
        .analog-behavior .needle{transform-origin:112px 333px;transform:rotate(14deg);transition:transform 48ms linear}
        .analog-behavior[data-on=false] .supply g{opacity:.48}
        .analog-behavior summary{display:flex;align-items:center;gap:10px;justify-content:center;cursor:pointer;font:11px Panel,sans-serif;letter-spacing:.16em;color:#c6c1bd;padding:5px}
        .analog-behavior summary::-webkit-details-marker{display:none}
        .analog-selector{width:24px;height:24px;border-radius:50%;background:conic-gradient(#686868,#eeeae3,#565453,#a4a09d,#454342,#e2e1df,#686868);box-shadow:inset 0 0 0 1px #ccc8,0 0 0 2px #181819,1px 3px 4px #000;position:relative}
        .analog-selector:after{content:'';position:absolute;inset:1px 11px 13px;background:#201e1c;box-shadow:1px 0 #fff7;transform-origin:center 11px;transform:rotate(-42deg)}
        details[open] .analog-selector:after{transform:rotate(42deg)}
        .analog-behavior .character-main-knob{display:flex;flex-direction:column;align-items:center;min-width:64px}
        .analog-behavior .character-main-knob:focus-visible{outline:1px solid #e7b487}
        .analog-behavior details[open] summary{margin-bottom:7px}
        .analog-behavior[data-no-sag=true] details .p-knob{opacity:.48}
        .analog-behavior .sag-note{display:none;color:#d7c8b5;text-align:center;font:11px Panel,sans-serif}
        .analog-behavior[data-no-sag=true] .sag-note{display:block}
        @media(prefers-reduced-motion:reduce){.analog-behavior .needle{transition:none}}
      </style>
      <div class="char-head"><span>ANALOG BEHAVIOR</span>
        <button type="button" aria-label="Analog Behavior" class="tactile-btn analog-power" aria-pressed="false"><span class="tactile-led"></span>OFF</button>
      </div>
      <svg class="supply" viewBox="0 0 224 44" aria-label="Voice supply" role="meter" aria-valuemin="0" aria-valuemax="100" aria-valuenow="100">
        <g>
          <path d="M32 16 Q112 -4 192 16" fill="none" stroke="#a8a292" stroke-width=".7"/>
          <path d="M32 16 Q52 11 72 8.5" fill="none" stroke="#ce493a" stroke-width="2"/>
          ${ticks}
          <text x="10" y="25">−</text><text x="203" y="25">+</text>
          <text x="112" y="36" text-anchor="middle">SUPPLY</text>
          <path class="needle" d="M112 5 L110.5 26 H113.5 Z" fill="#ff5137" stroke="#ff8866" stroke-width=".45"/>
        </g>
      </svg>
      <div class="character-main-knobs"></div>
      <details><summary><span class="analog-selector" aria-hidden="true"></span>ADVANCED</summary>
        <div class="character-main-knobs"></div><small class="sag-note">Raise Sag to hear Coupling and Recovery</small></details>`;
    panel.querySelector('.character-device-picker').before(section);
    const toggle = section.querySelector('button');
    const meter = section.querySelector('.supply');
    const needle = meter.querySelector('.needle');
    function supply(drop) {
      // The highest per-voice drop is 1.5 at full demand and full Sag.
      const level = 1-Math.min(1,Math.max(0,drop/1.5));
      needle.style.transform = 'rotate(' + (28*level-14) + 'deg)';
      const percent = String(Math.round(100*level));
      if (meter.getAttribute('aria-valuenow') !== percent) meter.setAttribute('aria-valuenow', percent);
    }
    function power(on) {
      section.dataset.on = String(on);
      toggle.setAttribute('aria-pressed', String(on));
      toggle.classList.toggle('on', on);
      toggle.lastChild.nodeValue = on ? 'ON' : 'OFF';
      if (!on) supply(0);
    }
    power(false);
    backend.addEventListener('prophecyTelemetry', data => {
      if (panel.dataset.mode==='analog' && section.dataset.on === 'true' && Number.isFinite(data?.analogDrop)) supply(data.analogDrop);
    });
    toggle.addEventListener('click', () => {
      const on = toggle.getAttribute('aria-pressed') !== 'true';
      power(on);
      bridge.setNormalized('analog_enabled', Number(on));
    });
    const rows = section.querySelectorAll('.character-main-knobs');
    const sync = new Map();
    const knobs = [
      ['Drift', .35, 'Slow shared and individual tuning movement'],
      ['Sag', .5, 'Load-dependent tuning, cutoff and saturation'],
      ['Warmth', .25, 'Asymmetric input saturation and filter drive'],
      ['Coupling', .75, 'How strongly other voices affect this voice'],
      ['Recovery', .5, 'Supply recovery from 100 to 900 ms']
    ];
    knobs.forEach(([label, initial, hint], index) => {
      const id = 'analog_' + label.toLowerCase();
      const slot = document.createElement('div');
      slot.className = 'character-main-knob';
      slot.dataset.analog = id;
      slot.tabIndex = 0;
      slot.title = hint;
      slot.setAttribute('role', 'slider');
      slot.setAttribute('aria-label', label);
      slot.setAttribute('aria-valuemin', '0');
      slot.setAttribute('aria-valuemax', '100');
      rows[index < 3 ? 0 : 1].append(slot);
      let updating = true;
      let value = initial;
      function display(v) {
        value = v;
        if (id === 'analog_sag') section.dataset.noSag = String(v <= 0);
        slot.setAttribute('aria-valuenow', String(Math.round(v*100)));
        if (id === 'analog_recovery') {
          const ms = Math.round(100+800*v) + ' ms';
          slot.setAttribute('aria-valuetext', ms);
          slot.title = 'Recovery · ' + ms;
        }
      }
      function feedback(v) {
        const ms = id === 'analog_recovery';
        window.prophecyGlass?.showParameter(label.toUpperCase(), Math.round(ms ? 100+800*v : 100*v),
          ms ? 'ms' : '%', 'ANALOG BEHAVIOR', Math.round(v*100));
      }
      const knob = window.__prophecyHardwareUI.createKnob(slot, {
        customKeys:true, formatValue:id === 'analog_recovery' ? v => Math.round(100+800*v)+' ms' : undefined,
        size:index < 3 ? 66 : 54, label:label.toUpperCase(), value:initial,
        ticks:true, knurled:true, onChange:v => {
          if (updating || bridge.suppress) return;
          display(v);
          feedback(v);
          bridge.setNormalized(id,v);
        }
      });
      updating = false;
      display(initial);
      const apply = v => {
        updating = true;
        try { knob.setValue(v); display(v); } finally { updating = false; }
      };
      sync.set(id, apply);
      slot.addEventListener('keydown', e => {
        const next = {ArrowUp:value+.01, ArrowRight:value+.01, ArrowDown:value-.01,
          ArrowLeft:value-.01, Home:0, End:1}[e.key];
        if (next === undefined) return;
        e.preventDefault();
        apply(Math.max(0,Math.min(1,next)));
        feedback(value);
        bridge.setNormalized(id,value);
      });
      slot.addEventListener('pointerdown', e => {
        if (e.button !== 0) return;
        bridge.gesture(id,'begin');
        const end = () => {
          bridge.gesture(id,'end');
          for (const type of ['pointerup','pointercancel','blur']) window.removeEventListener(type,end,true);
        };
        for (const type of ['pointerup','pointercancel','blur']) window.addEventListener(type,end,true);
      },true);
    });
    backend.addEventListener('prophecyHostState', state => {
      if ('analog_enabled' in state) power(state.analog_enabled >= .5);
      for (const [id, apply] of sync) if (id in state) apply(state[id]);
    });
  }
  function tubeMonitor(chamber,backend) {
    const root=document.createElement('div');
    root.className='tube-monitor';
    root.innerHTML=`<button type="button" class="tm-display" hidden aria-pressed="false"
      title="Pause / resume display only" aria-label="Pause oscilloscope and meters">
      <canvas width="640" height="414"></canvas></button>`;
    chamber.append(root);
    const scope=document.createElement('button');
    scope.type='button';
    scope.className='tm-switch';
    scope.setAttribute('aria-pressed','false');
    scope.setAttribute('aria-label','Show oscilloscope');
    scope.innerHTML='<span>TUBE</span><i></i><span>SCOPE</span>';
    const meter=document.createElement('div');
    meter.className='tm-delta';
    meter.innerHTML=`
      <div title="55–420 Hz band level, output minus input"><span>BODY</span><i></i><b>—</b></div>
      <div title="Crest factor change. Negative values mean less peak contrast."><span>CREST</span><i></i><b>—</b></div>
      <div title="RMS change across the complete insert"><span>LEVEL</span><i></i><b>—</b></div>
      <div class="tm-scale"><span>Δ dB</span><span>−6</span><span>0</span><span>+6</span><span>200 ms</span></div>`;
    chamber.after(scope,meter);
    const rows=Array.from(meter.querySelectorAll('i'));
    function updateMeter(v){
      rows.forEach((bar,j)=>{
        const power=v?.[5+j];
        const delta=power>0?10*Math.log10(power):null;
        const text=delta===null?'—':(delta>=.05?'+':'')+(Math.abs(delta)<.05?0:delta).toFixed(1);
        if(bar.nextElementSibling.textContent===text)return;
        bar.nextElementSibling.textContent=text;
        bar.style.setProperty('--len',Math.min(50,Math.abs(delta)*50/6)+'%');
        bar.classList.toggle('loss',delta<0);
      });
    }
    const face=root.firstElementChild, ctx=face.querySelector('canvas').getContext('2d');
    const empty=new Float32Array(1200);
    let frozen=false, grid, values=empty, peak=.005, start=0;
    function draw(){
      const w=2;
      let c=ctx;
      c.save();c.scale(w,w);c.translate(0,-62);
      const txt=(s,x,y,size,color,align='center',font='monospace')=>{c.fillStyle=color;c.font='bold '+size+'px '+font;c.textAlign=align;c.fillText(s,x,y)}
      const grad=(g,...colors)=>{colors.forEach((color,i)=>g.addColorStop(i/(colors.length-1),color));return g}
      const lin=(y,b,...colors)=>grad(c.createLinearGradient(0,y,0,b),...colors)
      const rad=(x,y,r,...colors)=>grad(c.createRadialGradient(x,y,0,x,y,r),...colors)
      const line=(pts,col,l)=>{c.beginPath();pts.forEach(([x,y],j)=>j?c.lineTo(x,y):c.moveTo(x,y));c.strokeStyle=col;c.lineWidth=l;c.stroke()}
      
      if(!grid){
       grid=document.createElement('canvas');
       grid.width=640; grid.height=414;
       c=grid.getContext('2d');
       c.scale(w,w);c.translate(0,-62)
       c.fillStyle=rad(160,165,167,'#153832','#112e27','#0e241f','#081713','#030908');c.fillRect(0,55,320,220)
       let seed=14
       for(let j=0;j<32000;j++){
       const rnd=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296)
       c.fillStyle=j%2?'rgba(154,255,194,.04)':'rgba(0,0,0,.1)';c.fillRect(rnd()*320,65+rnd()*200,.7,.7)}
       const map=(x,y)=>[160+x,165+y]; for(let i=-8;i<=8;i++)line(Array.from({length:31},(_,j)=>map(18*i,(j-15)*6)),i?'#6ba48466':'#98d3a29e',i?.5:.8)
       for(let i=-5;i<=5;i++)line(Array.from({length:51},(_,j)=>map((j-25)*6,18*i)),i?'#6ba48466':'#98d3a29e',i?.5:.8)
       for(let i=-39;i<=39;i++){let d=i%5?1.2:2.6;line([map(i*3.6,-d),map(i*3.6,d)],'#a3dab599',.55);if(Math.abs(i)<23)line([map(-d,i*3.6),map(d,i*3.6)],'#a3dab599',.55)}
      
      }
      c=ctx;
      c.drawImage(grid,0,62,320,207);
       for(let j=0;j<2;j++){
       const pts=[]
      
       for(let i=0;i<380;i++)pts.push([23.2+i*.72,165-values[2*(start+i)+j]*46/peak])
       c.save();c.globalCompositeOperation='lighter';c.lineJoin='round'
       const col=j?'#4aff96':'#ffb452'
       const fade=(col)=>{const g=c.createLinearGradient(23.2,0,296.8,0);g.addColorStop(0,'transparent');g.addColorStop(.055,col);g.addColorStop(.945,col);g.addColorStop(1,'transparent');return g}
       for(const [width,alpha] of [[11,'09'],[6,'14'],[3,'2a'],[1.7,'5a']])line(pts,fade(col+alpha),width)
       c.shadowColor=col;c.shadowBlur=3*w;line(pts,fade(j?'#93ffc1':'#ffcf79'),j?1.24:.88);c.restore()
       }
       for(let i=69;i<264;i+=1.65)line([[0,i],[320,i]],'#0000001d',.42)
       txt('CH I   IN',120,108,9.4,'#efc687');txt('CH II   OUT',200,108,9.4,'#96eec1')
       txt(frozen?'Ⅱ  PAUSED':'12AX7    •    2.5 ms/div',160,234,9,frozen?'#ffe0a5':'#8bbca2')
      c.fillStyle=lin(70,130,'#ffffff3d','#fbfcff0c','#ffffff00');c.beginPath();c.moveTo(22,130);c.bezierCurveTo(41,53,145,69,262,78);c.lineTo(236,108);c.quadraticCurveTo(97,95,22,130);c.fill()
      c.beginPath();c.moveTo(38,109);c.bezierCurveTo(79,56,180,88,232,77);c.strokeStyle='#ffffff44';c.lineWidth=1.1;c.stroke()
      c.beginPath();c.moveTo(284,110);c.quadraticCurveTo(307,145,298,182);c.strokeStyle='#e8fffa17';c.lineWidth=5;c.stroke()
      c.beginPath();c.moveTo(78,249);c.quadraticCurveTo(176,261,241,247);c.strokeStyle='#ffffff24';c.lineWidth=1.3;c.stroke()
      ctx.restore();
    }
    // Lock to a rising edge of the input. Both channels share the same
    // trigger and scale so phase and amplitude differences remain visible.
    function capture(frame){
      let max=0;
      for(const v of frame)max=Math.max(max,Math.abs(v));
      peak=Math.max(.005,peak*.85,max);
      start=110;
      for(let n=0;n<=220;n++){
        const i=2*(190+n);
        if(frame[i-2]<=0 && frame[i]>0){start=n;break;}
      }
      values=frame;
      draw();
    }
    function sync(){
      face.setAttribute('aria-pressed',String(frozen));
      backend.emitEvent('prophecyTubeScope',{active:!face.hidden&&!frozen});
      if(!face.hidden)draw();
    }
    scope.onclick=()=>{
      face.hidden=!face.hidden;
      scope.setAttribute('aria-pressed',String(!face.hidden));
      frozen=false;
      values=empty;peak=.005;
      sync();
    };
    face.onclick=()=>{frozen=!frozen;sync()};
    return data=>{
      if(frozen)return;
      const v=data.characterDevice;
      if(!data.characterActive || data.characterType!==1 || !v || v.length<5){
        updateMeter(null);
        if(!face.hidden && values!==empty)capture(empty);
        return;
      }
      updateMeter(v);
      if(!face.hidden && data.tubeTrace?.length===1200)capture(data.tubeTrace);
    };
  }
  const devices = ['tube', 'plasma', 'spring', 'ferro', 'neon', 'rotary'];
  function mountPanels(backend) {
    const style=document.createElement("style");
    style.textContent=`#reset-btn,#character-toggle,.character-top,.analog-behavior .supply,.analog-behavior summary{display:none!important}
.editor-actions{display:flex;align-items:center;gap:10px}
.studyBtn{height:35px;padding:0 14px;background:linear-gradient(#2a2b30,#16171b);color:#dedbd9;font:12px Panel,sans-serif;letter-spacing:1.4px;border:1px solid #424348;border-radius:5px;box-shadow:0 2px 3px #0008,inset 0 1px #ffffff12;cursor:pointer;white-space:nowrap}
.studyBtn:hover{filter:brightness(1.2)}
.studyBtn[aria-expanded=true]{background:#111215;box-shadow:inset 0 2px 6px black,inset 0 -2px #ddd6ca;color:white}
.studyBtn b,.voice b{display:inline-block;width:7px;height:7px;background:#1a1010;border-radius:50%;box-shadow:0 1px 1px #ffffff42,inset 0 1px 2px black;margin-right:9px;vertical-align:2px}
.studyBtn.live b,.voice.live b{background:#ff5240;box-shadow:0 0 4px #ff3925,0 0 10px #f2261aaa,inset 0 1px 1px #ffc5a7}
#character-panel{width:360px;flex:0 0 360px;height:804px;min-height:0;padding:18px 19px;gap:12px;scrollbar-width:thin;scrollbar-color:#68676b #202024;overflow-x:hidden}
#character-panel>*{flex-shrink:0}
#character-panel[data-mode=analog]>:not(.analog-behavior),#character-panel[data-mode=fx] .analog-behavior{display:none!important}
#character-panel .analog-behavior{height:100%;padding:0;border:none;box-shadow:none;display:flex;flex-direction:column;justify-content:space-between}
#character-panel .char-head{font-size:15px;letter-spacing:.15em}
#character-panel .char-head button{min-width:45px;height:31px}
#character-panel .analog-behavior .char-head{font-size:17px;margin:0}
#character-panel .analog-behavior .knob-label{font-size:12px;letter-spacing:.15em}
#character-panel .knob-val{font:11px monospace;color:#b6c2c9;margin-top:1px}
#character-panel .analog-behavior .character-main-knobs{gap:4px}
.sectionTitle{display:flex;gap:10px;align-items:center;color:#c5c0bc;font:11px Panel,sans-serif;letter-spacing:2px;text-transform:uppercase}
.sectionTitle:before,.sectionTitle:after{content:'';flex:1;height:2px;background:#0e0f10;box-shadow:0 1px #ffffff20}
.face{padding:6px;background:linear-gradient(160deg,#68696a,#222328 10%,#0a0a0b 65%,#414144);border-radius:15px;box-shadow:0 2px 3px #000,0 3px 1px #ffffff29,inset 0 1px 1px #ffffff54}
.face svg{display:block;width:100%;border-radius:10px;background:#110f0e}
.face .lamp{transition:opacity .35s}
[data-on=false] .face .lamp{opacity:.36}
#pointer{transform-origin:156px 163px;transition:transform 75ms linear}
.voices{display:grid;grid-template-columns:repeat(6,1fr);gap:7px;background:linear-gradient(#0c0d0f,#191a1d);border-radius:6px;box-shadow:inset 0 2px 6px black,0 1px 1px #ffffff38;padding:13px 9px}
.voice{display:flex;flex-direction:column;gap:10px;align-items:center;color:#acaeaf;font:11px monospace}
.voice b{margin:0 6px 0 0;vertical-align:1px}
.voice i{width:37px;height:9px;position:relative;background:repeating-linear-gradient(90deg,#535455 0 1px,transparent 1px 4px)}
.voice i:before{content:'';position:absolute;left:18px;width:1px;height:11px;background:#969590;top:-1px}
.voice i:after{content:'';position:absolute;left:var(--pitch,50%);width:3px;top:-1px;height:11px;background:#ff9b69;box-shadow:0 0 6px #ff6c33;transition:left .14s}
.voice:not(.live) i:after{opacity:.12}
#character-panel .character-device-picker button{font-size:12px!important;height:34px}
#character-panel .character-routing{grid-template-columns:1fr 1fr 80px}
#character-panel .character-routing select{font-size:11px}
#character-panel .character-fx.char-active{gap:10px;margin:0;padding:12px 0 0;flex:1 0 auto;justify-content:space-evenly}
#character-panel .character-window{width:100%;height:auto;aspect-ratio:480/311;flex:none;margin:0 auto}
#character-panel .character-main-knob .knob-label{font-size:11px}
#character-panel .character-fx .tube-advanced summary{justify-content:center;min-height:40px}
#character-panel .advanced-lever{display:none}
#character-panel .character-signal-meter{margin-top:auto}
#character-panel .tube-advanced[open] summary{margin-bottom:8px}
#character-panel .tube-advanced .character-advanced-control{min-width:0}
#character-panel .tube-advanced .knob-val{font-size:10px}
#character-panel .analog-behavior .sag-note{font-size:10px;margin-top:3px}
#character-panel .analog-behavior details{display:block}
#character-panel [data-analog] svg{touch-action:none}
@media(prefers-reduced-motion:no-preference){.reveal{animation:reveal .18s ease-out}@keyframes reveal{from{opacity:.4;transform:translateX(5px)}to{opacity:1;transform:none}}}
#character-panel .character-main-knob svg,#character-panel .character-advanced-control svg{touch-action:none}
#character-panel .fxTitle{margin:0}
#character-panel .character-fx .character-main-knob .p-knob{width:70px;height:70px}
body.juce-hosted:has(#character-panel:not(.is-hidden)) .editor-bar{width:2020px!important}
#character-panel .analog-behavior .supply{display:block!important;position:absolute;clip-path:inset(100%);width:1px;height:1px}
`;
    document.head.append(style);
    const $=s=>document.querySelector(s), all=s=>Array.from(document.querySelectorAll(s));
    const panel=$('#character-panel'), a=$('.analog-behavior');
    $('.editor-actions').insertAdjacentHTML('beforeend','<button class="studyBtn" id="ana" aria-controls="character-panel"><b></b>ANALOG</button><button class="studyBtn" id="fx" aria-controls="character-panel"><b></b>CHARACTER FX</button>');
    const analog=$('#ana'),fx=$('#fx');
    let ticks='';
    for(let i=0;i<=40;i++){
     const ang=(i-20)*2.3, col=i<8?'#af3723':'#392c24';
     ticks+='<g transform="rotate('+ang+' 156 163)"><path d="M156 25v'+(i%5?i%2?5:8:13)+'" stroke="'+col+'" stroke-width="'+(i%5?1:2)+'"/>'+(i%10?'':'<text x="156" y="52" text-anchor="middle" fill="'+col+'" font-size="12">'+i*2.5+'</text>')+'</g>'
    }
    const title=s=>'<div class="sectionTitle">'+s+'</div>';
    a.querySelector('.char-head').insertAdjacentHTML('afterend',`
    <div class="face"><svg viewBox="0 0 312 190" aria-hidden="true">
    <defs>
    <radialGradient id="paper" cx=".5" cy=".63" r=".7"><stop stop-color="#fff1cf"/><stop offset=".61" stop-color="#ebd3a1"/><stop offset=".86" stop-color="#b38e5c"/><stop offset="1" stop-color="#59432d"/></radialGradient>
    <linearGradient id="glass" x2=".18" y2="1"><stop stop-color="white" stop-opacity=".36"/><stop offset=".36" stop-color="white" stop-opacity=".03"/><stop offset="1" stop-opacity=".28"/></linearGradient>
    <linearGradient id="case" x2="0" y2="1"><stop stop-color="#46433d"/><stop offset=".08" stop-color="#2a2928"/><stop offset="1" stop-color="#0c0d0e"/></linearGradient>
    <radialGradient id="pin"><stop stop-color="#bdb6a4"/><stop offset=".65" stop-color="#706c65"/><stop offset=".8" stop-color="#353333"/><stop offset="1" stop-color="#111"/></radialGradient>
    <filter id="shadow"><feGaussianBlur stdDeviation="1.6"/></filter>
    </defs>
    <g class="lamp" font-family="Panel,sans-serif" fill="#342b22">
    <rect x="3" y="3" width="306" height="184" rx="8" fill="url(#paper)"/>
    <path d="M53 64 A143 143 0 0 1 259 64" fill="none" stroke="#3b2c23" stroke-width="1.4"/>
    <path d="M53 64 A143 143 0 0 1 90 36" fill="none" stroke="#b73520" stroke-width="5"/>${ticks}
    <text x="156" y="88" text-anchor="middle" font-size="16" letter-spacing="3">SUPPLY</text>
    <text x="156" y="104" text-anchor="middle" font-size="9" letter-spacing="2">RESERVE %</text>
    <text x="28" y="121" font-size="10" letter-spacing="1.3">SAG</text><text x="242" y="121" font-size="10" letter-spacing="1.3">FULL</text>
    </g>
    <g id="pointer"><path d="M157 165 L159 22 L161 165Z" fill="#301400" opacity=".46" filter="url(#shadow)"/><path d="M153 163 L155.2 17 H156.8 L159 163Z" fill="#9a200e"/><path d="M155 163 L155.7 18" stroke="#ff4823"/></g>
    <path d="M0 140 Q156 154 312 140 V190 H0Z" fill="url(#case)"/>
    <path d="M108 181 A48 48 0 0 1 204 181" fill="url(#case)" stroke="#151516" stroke-width="2"/>
    <circle cx="156" cy="163" r="12" fill="url(#pin)"/><path d="M150 166l12 -6" stroke="#1b1b1c" stroke-width="2"/>
    <path d="M6 5H306V49L6 107Z" fill="url(#glass)" opacity=".6"/>
    <rect x="2" y="2" width="308" height="186" fill="none" stroke="#000" stroke-opacity=".32" stroke-width="5" rx="8"/>
    </svg></div>${title('Voice character')}`);
    const detail=a.querySelector('details');detail.open=true;
    detail.insertAdjacentHTML('beforebegin',title('Power supply'));
    a.insertAdjacentHTML('beforeend',title('Voice drift')+'<div class="voices">'+Array.from({length:6},(_,i)=>'<div class="voice"><span><b></b>0'+(i+1)+'</span><i></i></div>').join('')+'</div>');
    panel.querySelector('.character-device-picker').insertAdjacentHTML('beforebegin','<div class="char-head fxTitle"><span>CHARACTER FX</span><small style="font:10px Panel;letter-spacing:2px;color:#bcb8b5">INSERT</small></div>');
    all('.character-fx summary').forEach(el=>el.insertAdjacentHTML('afterbegin','<span class="analog-selector"></span>'));
    const voices=all('.voice'), needle=$('#pointer');
    function show(mode){
      panel.dataset.mode=mode;
      panel.classList.toggle('is-hidden',!mode);
      panel.setAttribute('aria-label',mode==='analog'?'Analog Behavior':'Character FX');
      analog.setAttribute('aria-expanded',mode==='analog');
      fx.setAttribute('aria-expanded',mode==='fx');
      panel.scrollTop=0;
      panel.classList.remove('reveal');
      if(mode){void panel.offsetWidth;panel.classList.add('reveal')}
    }
    analog.onclick=()=>show(panel.dataset.mode==='analog'?'':'analog');
    fx.onclick=()=>show(panel.dataset.mode==='fx'?'':'fx');
    $('#character-close').addEventListener('click',()=>show(''));
    show('');
    function reflect(){
      const on=a.dataset.on==='true';
      analog.classList.toggle('live',on);
      fx.classList.toggle('live',!!$('.char-active .char-head button.on'));
      if(!on){
        needle.style.transform='rotate(46deg)';
        voices.forEach(v=>v.classList.remove('live'));
      }
    }
    const observe=new MutationObserver(reflect);
    observe.observe(a,{attributes:true,attributeFilter:['data-on']});
    all('.character-fx .char-head button').forEach(b=>observe.observe(b,{attributes:true,attributeFilter:['class']}));
    reflect();
    backend.addEventListener('prophecyTelemetry',data=>{
      if(panel.dataset.mode!=='analog'||a.dataset.on!=='true'||!Number.isFinite(data?.analogDrop))return;
      needle.style.transform='rotate('+(46-92*data.analogDrop/1.5)+'deg)';
      voices.forEach((v,i)=>{
        v.classList.toggle('live',!!(data.analogActive & (1<<i)));
        v.style.setProperty('--pitch',(50+11*(data.analogDrift?.[i]||0))+'%');
      });
    });
  }
  function mount() {
    const bridge = window.ProphecYBridge;
    if (!bridge?.enabled) return;
    const backend = window.__JUCE__.backend;
    const style = document.createElement('style');
    style.textContent = `
      #character-panel .tm-delta{margin:2px 4px 0;border:1px solid #070709;border-radius:6px;padding:9px 11px 6px;background:linear-gradient(172deg,#191c1e,#0d0f11 60%);box-shadow:inset 0 3px 6px #000c,0 1px 1px #ffffff41;font:600 10px monospace;letter-spacing:1px;color:#d3d1c8;flex:none}
      #character-panel .tube:has(details[open]) .tm-delta{display:none}
      .tm-delta>div{display:flex;align-items:center;justify-content:space-between;height:17px}
      .tm-delta span:first-child{width:47px}
      .tm-delta b,.tm-delta .tm-scale span:last-child{width:47px;text-align:right}
      .tm-delta i{flex:1;position:relative;height:7px;background:#333639;box-shadow:inset 0 1px 2px #000}
      .tm-delta i::after{content:"";position:absolute;inset:0;background:linear-gradient(90deg,transparent calc(50% - .5px),#ece3cf 50%,transparent calc(50% + 1px)),repeating-linear-gradient(90deg,#0c0d0e 0 1px,transparent 1px 3.125%)}
      .tm-delta i::before{content:"";position:absolute;left:50%;height:100%;width:var(--len,0%);background:#ffaf57;box-shadow:0 0 5px #ff8d3e75}
      .tm-delta i.loss::before{left:auto;right:50%;background:#8dd6e8;box-shadow:0 0 5px #8dd6e863}
      .tm-delta i.loss+b{color:#aee6ef}
      .tm-delta i:not(.loss)+b{color:#ffd19c}
      .tm-delta .tm-scale{font:9px monospace;color:#aaa9a5;letter-spacing:.2px;height:14px}
      .tube-monitor{position:absolute;inset:0;z-index:3;pointer-events:none;font:11px monospace;letter-spacing:.4px;color:#ddd4bd;text-shadow:0 1px 2px black}
      .tube-monitor [hidden]{display:none!important}
      #character-panel .character-fx.tube.char-active{gap:6px}
      #character-panel .tm-display{position:absolute;inset:0;width:100%;height:100%;cursor:pointer;pointer-events:auto;padding:0;border:none;border-radius:999px;background:#04110e;overflow:hidden}
      .tm-display canvas{display:block;width:100%;height:100%}
      #character-panel .tm-switch{align-self:center;display:flex;align-items:center;justify-content:center;gap:9px;height:26px;flex:none;padding:0;margin:0 auto;background:none;box-shadow:none;cursor:pointer;border:0;font:700 13px Panel,sans-serif;color:#bcbab6}
      .tm-switch span{width:52px;text-align:left}
      .tm-switch span:first-child{text-align:right}
      .tm-switch[aria-pressed=false] span:first-child{color:#ffcb87}
      .tm-switch[aria-pressed=true] span:last-child{color:#b2f8d6}
      .tm-switch i{position:relative;width:46px;height:21px;border-radius:12px;background:#09090a;box-shadow:0 1px 1px #888,inset 0 3px 4px #000,inset 0 0 0 4px #151516}
      .tm-switch i::before{content:"";position:absolute;top:1px;left:3px;width:18px;height:18px;border-radius:50%;background:radial-gradient(circle,#ffb858 18%,#201f1d 23%,transparent 30%),linear-gradient(#faf4e6,#777,#ddd,#434343);box-shadow:0 2px 4px #000;transition:transform .12s}
      .tm-switch[aria-pressed=true] i::before{transform:translateX(22px);background:radial-gradient(circle,#9ffbd0 18%,#201f1d 23%,transparent 30%),linear-gradient(#faf4e6,#777,#ddd,#434343)}
      #character-panel .tm-switch:focus-visible,#character-panel .tm-display:focus-visible{outline:1px solid #ffca82;outline-offset:-2px}
      .juce-hosted .character-fx .character-window {
        border:0; border-radius:999px; background:transparent; box-shadow:0 2px 3px #050608a6;
      }
      .juce-hosted .character-fx .character-window > img:first-child,
      .juce-hosted .character-fx .character-window > .character-visual,
      .juce-hosted .character-fx .character-window > .character-spring-coils {scale:1.08}
      /* One capsule defines both the machined lip and its glass aperture.
         Crop the photographed surrounds out of the clear opening. */
      body.juce-hosted .character-fx:is(.tube,.spring,[data-character-type="4"]) .character-window {
        border:0; isolation:isolate; box-sizing:border-box; border-radius:999px;
        background:#101114; box-shadow:0 -1px 2px #000,0 1px 1px #ffffff45;
      }
      body.juce-hosted .character-fx:is(.tube,.spring,[data-character-type="4"]) .character-window::before {
        content:""; position:absolute; inset:0; border-radius:inherit; z-index:5;
        padding:5px; pointer-events:none;
        background:conic-gradient(from -36deg,#64646a,#e1e3e3 12%,#77797d 18%,#35373c 24%,#f3f4f4 32%,#747678 38%,#202327 49%,#85878b 60%,#373a3d 69%,#b9bcc0 78%,#434549 86%,#d6d8db 95%,#64646a);
        mask:linear-gradient(black 0 0) content-box,linear-gradient(black 0 0);
        mask-composite:exclude;
        box-shadow:inset 0 0 0 1px #141416,inset 0 0 0 2px #ffffff40,inset 0 0 0 3px #0004;
      }
      body.juce-hosted .character-fx:is(.tube,.spring,[data-character-type="4"]) .character-window::after {
        content:""; position:absolute; inset:4px; border-radius:inherit; z-index:4;
        opacity:1; pointer-events:none; background:none;
        box-shadow:inset 0 0 0 2px #101114,inset 0 3px 7px #000e,inset 0 -2px 2px #ffffff30;
      }
      body.juce-hosted .character-fx.tube .character-window > img:first-child {scale:1.23}
      body.juce-hosted .character-fx.spring .character-window > img {
        scale:1.42; transition:filter .22s ease;
      }
      body.juce-hosted .character-fx.spring .character-window.is-inactive > img {
        filter:brightness(.54) saturate(.12);
      }
      body.juce-hosted .character-fx.spring .character-spring-coils {
        clip-path:inset(28% 18% 26%); mask-image:linear-gradient(90deg,transparent 18%,black 38% 62%,transparent 82%);
      }
      body.juce-hosted .character-fx[data-character-type="4"] .character-window > :is(img,canvas) {
        scale:1.34; transform-origin:50% 64%;
      }
      .juce-hosted .character-fx details summary:focus-visible,
      .juce-hosted .character-main-knob:focus-within {outline:1px solid #e7b487;outline-offset:2px}
      .juce-hosted .character-main-knob {position:relative}
      .juce-hosted .character-main-knob > .character-keyboard-control {
        position:absolute;width:1px;height:1px;clip-path:inset(50%);overflow:hidden;
      }
    `;
    document.head.append(style);
    const panels = [];
    let monitor;
    for (const [index, device] of devices.entries()) {
      const card = document.querySelector('.character-fx.' + device)
        || document.querySelector('.character-fx[data-character-type="' + (index + 1) + '"]');
      const chamber = card?.querySelector('.character-window');
      if (!chamber) continue;
      const secondary = card.querySelector('.character-extra-controls, .generic > .char-knobs');
      if (secondary) {
        const advanced = document.createElement('details');
        advanced.className = 'tube-advanced';
        const summary = document.createElement('summary');
        summary.textContent = 'ADVANCED';
        secondary.before(advanced);
        advanced.append(summary, secondary);
        for (const dial of card.querySelectorAll('.character-main-knob')) {
          const field = dial.querySelector('.knob-label')?.textContent.trim().toLowerCase();
          const input = secondary.querySelector('input[data-param="character_' + device + '_' + field + '"]');
          if (!input) continue;
          const row = input.closest('label');
          input.setAttribute('aria-label', field);
          row.className = 'character-keyboard-control';
          dial.append(row);
        }
      }
      const advanced=card.querySelector('details.tube-advanced');
      if (advanced) {
        const face=document.createElement('span');
        face.className='advanced-lever';
        face.setAttribute('aria-hidden','true');
        advanced.querySelector('summary').prepend(face);
      }
      // Local light catches the glass where each mechanism sits.
      const light = document.createElement('div');
      const colors = ['255,132,38','133,179,255','226,175,91','151,215,232','255,167,61','228,182,118'];
      const centers = ['50% 66%','50% 49%','42% 56%','54% 73%','50% 53%','53% 48%'];
      light.style.cssText = 'position:absolute;inset:0;pointer-events:none;mix-blend-mode:screen;opacity:0;transition:opacity 85ms linear;background:radial-gradient(ellipse at ' + centers[index] + ',rgba(' + colors[index] + ',.42),transparent 54%)';
      if (!['rotary','spring','ferro'].includes(device)) chamber.append(light);
      if (device === 'tube') { light.style.transitionDuration = '280ms'; monitor=tubeMonitor(chamber,backend); }
      panels[index] = {card, light, coil:chamber.querySelector('.character-spring-coils')};
    }
    const panel = document.getElementById('character-panel');
    mountAnalog(panel, bridge, backend);
    mountPanels(backend);
    let previous = -1;
    backend.addEventListener('prophecyTelemetry', data => {
      if (document.hidden || panel.dataset.mode !== 'fx' || panel.classList.contains('is-hidden') || data?.characterType == null) return;
      if (monitor && panels[0].card.classList.contains('char-active')) monitor(data);
      const selected = data.characterActive ? data.characterType - 1 : -1;
      panels.forEach(({card,light,coil}, index) => {
        if (index !== selected && index !== previous) return;
        const active = index === selected && card.classList.contains('char-active');
        const power = active ? Number(data.characterChange || 0) : 0;
        const taps = data.characterDevice || [];
        if (coil) {
          const excitation = active ? Math.min(1, 5 * ((taps[2]||0) + (taps[3]||0))) : 0;
          const phase = performance.now() * .031;
          coil.style.transform = 'skewY(' + (.7 * excitation * Math.sin(phase)) + 'deg) scaleY('
            + (1 + .022 * excitation * Math.cos(phase)) + ')';

        }
        light.style.opacity = String(Math.min(0.84, Math.sqrt(Math.max(0,power)) * 1.5));
      });
      previous = selected;
    });
  }
  window.addEventListener('DOMContentLoaded', mount, {once:true});
})();
