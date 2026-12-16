import { chromium } from 'playwright-core';
import assert from 'node:assert/strict';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const browser = await chromium.launch({executablePath:process.env.CHROME,args:['--no-sandbox']});
try {
  const p = await browser.newPage({viewport:{width:1668,height:1100}});
  p.setDefaultTimeout(3000);
  const errors=[];
  p.on('pageerror',e=>{console.error(e.message);errors.push(e.message)});
  await p.addInitScript({path:resolve('plugin/ui/web/CharacterVoices.js')});
  await p.addInitScript(()=>{
    const listeners={};
    window.events=[];
    window.pushStateEvent=(name,payload)=>listeners[name].forEach(fn=>fn(payload));
    window.__JUCE__={backend:{
      addEventListener(name,fn){(listeners[name]??=[]).push(fn)},
      emitEvent(name,payload){events.push({name,...payload})}
    }};
  });
  await p.goto(pathToFileURL(resolve('plugin/ui/web/ProphecY_v3_0.html')).href);
  await p.evaluate(()=>{
    const tracks=Array.from({length:6},()=>Array.from({length:64},()=>({note:60,velocity:0})));
    pushStateEvent('prophecySequenceState',{tracks});
    pushStateEvent('prophecyHostState',{nrpn_0169:1,runtime_sequence_play:0});
  });
  const pads=p.locator('#step-seq > *:visible'), cells=p.locator('#tracks .node:visible');
  const last=name=>p.evaluate(n=>events.filter(e=>e.name===n).at(-1),name);
  assert.equal(await pads.count(),16);
  assert.equal(await cells.count(),0);
  await p.click('#expandSeq');
  assert.equal(await cells.count(),96);
  assert.equal(await pads.count(),0);
  await cells.nth(95).dblclick();
  const edit=await last('prophecySequenceEdit');
  assert.deepEqual([edit.track,edit.step],[5,15]);
  assert(edit.velocity>0);
  await p.click('#copy2');
  await p.locator('#overview button').nth(3).click();
  await p.click('#paste2');
  assert.equal((await last('prophecySequenceBatch')).cells[0].step,63);
  await p.click('#undo2');
  assert.equal((await last('prophecySequenceBatch')).cells[0].velocity,0);
  await p.locator('#tracks .channel').first().getByText('S',{exact:true}).click();
  assert.equal((await last('prophecySequenceMask')).mask,1);
  await p.click('#play2');
  assert.equal((await last('prophecyParameter')).id,'runtime_sequence_play');
  await p.click('#follow');
  await p.evaluate(()=>pushStateEvent('prophecyTelemetry',{sequenceStep:18}));
  assert.equal(await p.locator('#tracks .node.running').count(),6);
  await p.click('#foldSeq');
  assert.equal(await pads.count(),16);
  assert.equal(await p.inputValue('#native-seq-track'),'5');
  await p.click('#arp-advanced-btn');
  assert(await p.isVisible('#seq-advanced'));
  await p.click('#expandSeq');
  assert(!await p.isVisible('#seq-advanced'));
  assert.deepEqual(errors,[]);
  console.log('SEQ-03 OK');
} finally { await browser.close(); }
