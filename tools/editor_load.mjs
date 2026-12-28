// Run from the repository root. With a bundle, use the Windows host and
// WebView2. Otherwise feed real engine telemetry into standalone Chromium.
import {chromium} from 'playwright-core';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {once} from 'node:events';
import {existsSync, writeFileSync, mkdtempSync, copyFileSync, mkdirSync, readFileSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {createHash} from 'node:crypto';
import {setTimeout as pause} from 'node:timers/promises';
import assert from 'node:assert/strict';

const [, , exe, bundle] = process.argv;
import {isolate} from './dsp27.mjs';
import {glassReference} from './dsp28.mjs';
const glassStudy=process.argv[4]==='--dsp28';
const paired=process.argv[4]==='--dsp29';
const audit=paired || glassStudy || process.argv[4]==='--dsp27';
const folder=paired?'dsp29':glassStudy?'dsp28':'dsp27';
const stress=audit || process.argv[4]==='--dsp26';
let mode='live';
let instances=1, pass=1, serial=0;
const temp = mkdtempSync(join(tmpdir(),'p6-editor-'));
const devices=['','Tube','Plasma','Spring','Ferrofluid','Neon','Rotary'];
class AttachmentError extends Error {}
async function attach(port,child) {
  let lastError,browser;
  const end=Date.now()+30000;
  // READY reports host creation. The WebView target may still be blank
  // or be replaced by JUCE while recovering the default user profile.
  while(Date.now()<end && child.exitCode===null){
    try {
      if(!browser?.isConnected())
        browser=await chromium.connectOverCDP('http://127.0.0.1:'+port,{timeout:4000});
      for(const context of browser.contexts()){
        for(const page of context.pages()){
          if(page.isClosed() || page.url()==='about:blank')continue;
          if(await page.evaluate(()=>document.readyState==='complete' &&
            !!document.querySelector('#fx') && !!window.__JUCE__?.backend))
            return page;
          lastError=new Error('Editor not mounted at '+page.url().slice(0,90));
        }
      }
    } catch(error){lastError=error;}
    await pause(150);
  }
  throw new AttachmentError('WebView2 editor unavailable on port '+port+' exit='+child.exitCode,{cause:lastError});
}
async function standalone(type){
  const browser=await chromium.launch({executablePath:process.env.CHROME,headless:true});
  const page=await browser.newPage({viewport:{width:2100,height:1000}});
  await page.addInitScript({path:resolve('plugin/ui/web/CharacterVoices.js')});
  await page.addInitScript(t=>{
    const listeners=[];
    window.__JUCE__={backend:{
      addEventListener(name,fn){if(name==='prophecyTelemetry') listeners.push(fn);},
      emitEvent(){}
    }};
    window.feed=([peak,input,change,on,...values])=>{
      const data={leftPeak:peak,rightPeak:peak,characterType:t,characterActive:!!on,
        characterSampleRate:48000,characterInput:input,characterChange:change,
        characterDevice:values.slice(0,8),rotaryHorn:values[0],rotaryDrum:values[1],
        characterWetTrace:values.slice(8)};
      for(const fn of listeners) fn(data);
    };
  },type);
  await page.goto(pathToFileURL(resolve('plugin/ui/web/ProphecY_v3_0.html')).href);
  return page;
}
async function measure(type,playing,open){
  for(let attempt=0;;++attempt){
    try { return await runCase(type,playing,open,attempt); }
    catch(error){
      // Retry attachment only, before GO. Never discard a measured result.
      if(!(error instanceof AttachmentError) || attempt>=2) throw error;
      console.error(devices[type],playing,error);
      await pause(1500);
    }
  }
}
async function runCase(type,playing,open,attempt){
  const audio=join(temp,'audio.raw');
  const env={...process.env};
  // A previous WebView process can outlive its host on Windows.
  // Use a different endpoint for every visible editor in this run.
  const port=stress ? 19600+serial*3+attempt : 19291+12*attempt+2*(type-1)+Number(playing);
  let expectedProfile;
  if(bundle && open){
    env.WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS='--remote-debugging-port='+port;
    if(!audit && !stress && type===1) {
      // The original test always supplied a working host override, masking
      // failures in plugin-managed profiles. Test both paths on the real VST3.
      delete env.WEBVIEW2_USER_DATA_FOLDER;
      env.LOCALAPPDATA=join(temp,'local'+port);
      env.TEMP=join(temp,'temp'+port);
      mkdirSync(env.LOCALAPPDATA);
      mkdirSync(env.TEMP);
      if(!playing)writeFileSync(join(env.LOCALAPPDATA,'Prophec-Y'),'blocked');
      expectedProfile=join(playing?env.LOCALAPPDATA:env.TEMP,'Prophec-Y','WebView2');
    } else env.WEBVIEW2_USER_DATA_FOLDER=join(temp,'wv'+port);
  }
  const target=paired && mode==='baseline' ? process.argv[5] : bundle;
  const args=stress ? [type,+open,instances,audio,target,'--dsp26'] : [type,+open,+playing,audio,bundle||'local'];
  const child=spawn(exe,args,{env,stdio:['pipe','pipe','inherit']});
  const exit=once(child,'exit');
  const timeout=setTimeout(()=>child.kill(),stress?105000:60000);
  const lines=createInterface({input:child.stdout,crlfDelay:Infinity})[Symbol.asyncIterator]();
  let stats={meter:0,trace:0,fx:0,skipped:0,hidden:0};
  let page, result, cpu='NA', updates=0;
  const errors=[];
  try {
    assert.equal((await lines.next()).value,'READY');
    let metrics, before;
    if(open){
      page=bundle ? await attach(port,child) : await standalone(type);
      page.on('pageerror',e=>errors.push(String(e)));
      page.on('framenavigated',frame=>console.error('Editor navigation',frame.url().slice(0,100)));
      try {
        await page.locator('#fx').evaluate(el=>el.click());
      } catch(error){
        if(bundle && page.isClosed())throw new AttachmentError('Editor replaced before GO',{cause:error});
        throw error;
      }
      const picker='.character-device-picker [data-character-type="'+type+'"]';
      if(!bundle) await page.locator(picker).click();
      await page.locator(picker+'.active').waitFor({state:'visible',timeout:10000});
      await page.waitForFunction(()=>!document.hidden && document.querySelector('#character-panel').dataset.mode==='fx');
      if(audit && mode==='synth'){
        await page.locator('#character-close').evaluate(el=>el.click());
        await page.waitForFunction(()=>document.querySelector('#character-panel').classList.contains('is-hidden'));
      }
      if(expectedProfile)assert.ok(existsSync(expectedProfile),'Missing profile '+expectedProfile);
      await page.evaluate(()=>document.fonts.ready);
      await pause(400);
      const cdp=await page.context().newCDPSession(page);
      await cdp.send('Performance.enable');
      metrics=async()=>Object.fromEntries((await cdp.send('Performance.getMetrics')).metrics.map(x=>[x.name,x.value]));
      if(bundle) await page.evaluate(({t,synth})=>{
        window.measuredUpdates=0;
        window.__JUCE__.backend.addEventListener('prophecyTelemetry',data=>{
          if(data.activeOversampling===2 && (synth ? data.characterType==null : data.characterType===t && data.characterActive))
            ++window.measuredUpdates;
        });
      },{t:type,synth:audit && mode==='synth'});
      if(glassStudy) await page.evaluate(glassReference,mode);
      if(audit) await page.evaluate(isolate,glassStudy ? (['baseline','optimized'].includes(mode)?'live':'static') : mode);
      before=await metrics();
    }
    child.stdin.write('GO\n');
    for await(const line of lines){
      if(line==='FINISHED'){
        const after=await metrics();
        cpu=(100*(after.ThreadTime-before.ThreadTime)/(after.Timestamp-before.Timestamp)).toFixed(2);
        updates=await page.evaluate(()=>window.measuredUpdates);
        if(audit) stats=await page.evaluate(()=>window.dsp27);
        assert.ok(updates>=10,'Too few native panel updates at 2x');
        child.stdin.end('ACK\n');
      }
      if(line.startsWith('RESULT ')) result=line.slice(7);
      if(line.startsWith('[') && !bundle){
        const packet=JSON.parse(line);
        assert.equal(packet[3],1);
        await page.evaluate(x=>window.feed(x),packet);
        ++updates;
      }
    }
    assert.equal((await exit)[0],0);
    assert.ok(result);
    if(open && !bundle) assert.equal(updates,48);
    if(open && !bundle){
      const after=await metrics();
      cpu=(100*(after.ThreadTime-before.ThreadTime)/(after.Timestamp-before.Timestamp)).toFixed(2);
    }
    if(open) assert.ok(Number.isFinite(Number(cpu)));
    assert.deepEqual(errors,[]);
    const hash=createHash('sha256').update(readFileSync(audio)).digest('hex');
    if(audit){
      if(paired){
        assert.equal(stats.hidden,0);
        assert.ok(stats.meter>0 && (mode==='static'?stats.skipped>0:stats.fx>0));
        if(type===5 && mode!=='static') assert.ok(stats.trace>0);
      }
      const name=[devices[type],mode,pass].join('_');
      copyFileSync(audio+'.csv',join(folder,name+'.csv'));
      console.log([devices[type],mode,pass,result,cpu,updates,stats.meter,stats.trace,stats.fx,stats.skipped,stats.hidden,hash].join(','));
      return hash;
    }
    if(stress){
      const name=[devices[type],instances,+open,pass].join('_');
      copyFileSync(audio+'.csv',join('dsp26',name+'.csv'));
      console.log([devices[type],instances,+open,pass,result,cpu,updates,hash].join(','));
      return hash;
    }
    const [startup,peak]=result.split(',').slice(-2).map(Number);
    if(playing) assert.ok(peak>0);
    if(type===5 && !playing)
      assert.ok(Math.max(startup,peak)<1e-6, 'Neon idle transient: '+result);
    console.log([bundle?'vst3':'core',devices[type],+playing,+open,result,cpu,hash].join(','));
    return hash;
  } finally {
    clearTimeout(timeout);
    if(child.exitCode===null) child.kill();
    if(page && !bundle) await page.context().browser().close();
  }
}
try{
  if(audit){
    assert.ok(bundle);
    const hashes=new Map();
    instances=4;
    mkdirSync(folder,{recursive:true});
    console.log('device,mode,pass,cpu_ms_raw,elapsed_ms,renderer_pct,updates,meter,trace,fx_checks,skipped,hidden,sha256');
    for(pass of [1,2]) for(const t of (pass===1?[5,1,6]:[6,1,5])){
      const modes=['closed','live','synth','static','half','still'];
      if(t===5) modes.splice(3,0,'noScope');
      if(glassStudy){
        modes.splice(0,modes.length,'baseline','optimized');
        if(t===5)modes.push('reference','skipLeds','skipDb','skipNeedles','skipMidi','noLayer','isolated');
      }
      if(paired) modes.splice(0,modes.length,'baseline','optimized',...(t===6?[]:['static']));
      for(mode of (pass===1?modes:modes.reverse())){
        ++serial;
        const hash=await measure(t,true,mode!=='closed');
        if(paired){
          if(hashes.has(t)) assert.equal(hash,hashes.get(t),'Audio changed for '+devices[t]);
          hashes.set(t,hash);
        }
      }
    }
  }else if(stress){
    assert.ok(bundle);
    mkdirSync('dsp26',{recursive:true});
    console.log('device,instances,editor,pass,cpu_ms,elapsed_ms,renderer_pct,updates,sha256');
    for(pass of [1,2]) for(const t of (pass===1?[5,1,6]:[6,1,5]))
      for(instances of (pass===1?[1,4]:[4,1]))
        for(const open of (pass===1?[false,true]:[true,false])){
          ++serial;
          await measure(t,true,open);
        }
  }else{
  console.log('target,device,playing,editor,p50_us,p99_us,max_us,late,startup_peak,peak,renderer_thread_pct,sha256');
  const mismatch=[];
  for(const t of [6,1,2,3,4,5]) for(const playing of [true,false]){
    const first=Boolean((t+Number(playing))%2);
    const a=await measure(t,playing,first);
    const b=await measure(t,playing,!first);
    if(a!==b) mismatch.push([devices[t],playing]);
  }
  assert.deepEqual(mismatch,[],'Editor comparison differs: '+JSON.stringify(mismatch));
  }
} catch (error) {
  console.error('Editor measurement failed', error);
  throw error;
} finally {
  // WebView2 may still be flushing its profile after the host exits.
  // Retry from the root so newly created files are enumerated again.
  for(let retry=0; ;++retry){
    try { rmSync(temp,{recursive:true,force:true}); break; }
    catch(error){
      if(retry>=20 || !['ENOTEMPTY','EPERM','EBUSY','EACCES'].includes(error.code)) throw error;
      await pause(500);
    }
  }
}
