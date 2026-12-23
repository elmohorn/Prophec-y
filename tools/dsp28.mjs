// Test-only reference from 3cd1cc3. Reinstall the old output listener in
// the same WebView to avoid comparing timings across different CI machines.
export function glassReference(mode){
  const host=window.prophecyGlass;
  const $=s=>host.shadowRoot.querySelector(s);
  if(mode==='optimized' || mode==='isolated')return;
  const body=$('.display-body');
  body.style.contain='none';
  body.style.willChange='auto';
  if(mode==='noLayer')return;
  const ledRows=[$('#large-led-l'),$('#large-led-r')];
  const quality=$('#glass-quality');
  let activeQuality=0;
function setText(el,text){if(el.textContent!==text)el.textContent=text;}
function showQuality(){
  const requested=2**Number(quality.value);
  setText($('#glass-active-quality'),activeQuality
    ? (requested===activeQuality ? 'Active: '+activeQuality+'×'
       : 'Active: '+activeQuality+'× · '+requested+'× when the host restarts audio')
    : requested+'× when audio starts');
}
const lastLedCounts=[-1,-1];
host.setOutputTelemetry=(d)=>{
  const clips=Number(d?.clips)||0;
  const reset=$('#clip-reset');
  if(reset.hidden!==(clips===0))reset.hidden=clips===0;
  setText(reset,[clips&3?'OUTPUT CLIP':'',clips&12?'PRE-MASTER CLIP':''].filter(Boolean).join(' · '));
  const pre=[Number(d?.preMasterLeft)||0,Number(d?.preMasterRight)||0];
  const title=clips&12?'Clear clipping indicators · pre-master L/R '+pre.map(x=>x>0?(20*Math.log10(x)).toFixed(1)+' dBFS':'—').join(' / '):'Clear clipping indicators';
  if(reset.title!==title)reset.title=title;
  activeQuality=Number(d?.activeOversampling)||0;
  showQuality();
  if(mode!=='skipMidi')setText($('#glass-midi-activity'),d?.midiActivity||'Waiting for MIDI activity');
  const levels=[Number(d?.leftPeak)||0,Number(d?.rightPeak)||0];
  const rms=[Number(d?.leftRms)||0,Number(d?.rightRms)||0];
  levels.forEach((level,j)=>{
    const db=Math.max(-60,20*Math.log10(Math.max(1e-6,level)));
    const count=Math.max(0,Math.min(22,Math.round((db+48)/48*22)));
    if(mode!=='skipLeds' && count!==lastLedCounts[j]){
      [...ledRows[j].children].forEach((led,i)=>led.classList.toggle('on',i<count));
      lastLedCounts[j]=count;
    }
    if(mode!=='skipDb')setText($(j?'#db-r':'#db-l'),db.toFixed(1));
    const rmsDb=Math.max(-40,Math.min(3,20*Math.log10(Math.max(1e-6,rms[j]))));
    if(mode!=='skipNeedles')$(j?'#needle-r':'#needle-l').style.transform='rotate('+(-44+(rmsDb+40)/43*88)+'deg)';
  });
};
}
