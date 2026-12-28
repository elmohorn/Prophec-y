// Chromium interaction regression test with a mocked JUCE native event bridge.
import assert from 'node:assert/strict';
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({ ...(process.env.CHROME ? { executablePath: process.env.CHROME } : { channel: 'chrome' }), headless: true, args: ['--no-sandbox'] });
const page = await browser.newPage({ viewport: { width: 2100, height: 1000 } });
await page.addInitScript({path:resolve('plugin/ui/web/CharacterVoices.js')});
const errors = [];
page.on('pageerror', error => errors.push(String(error)));
await page.addInitScript(() => {
  window.__nativeEvents = [];
  window.__nativeListeners = {};
  window.__JUCE__ = {
    backend: {
      emitEvent: (name, payload) => window.__nativeEvents.push({ name, payload }),
      addEventListener: (name, callback) => { const previous=window.__nativeListeners[name];
        window.__nativeListeners[name]=data=>{previous?.(data);callback(data);}; }
    }
  };
});
try {
  await page.goto(pathToFileURL(resolve('plugin/ui/web/ProphecY_v3_0.html')).href);
  await page.waitForFunction(() => window.__nativeEvents?.some(e => e.name === 'prophecyReady'), { timeout: 15000 });
  const glass = page.locator('prophecy-glass-panel');
  // DSP-28: changing views must show the latest packet immediately, without
  // writes to the hidden meter. Clip updates bypass all display gates.
  await page.evaluate(() => {
    const host=window.prophecyGlass;
    const $=s=>host.shadowRoot.querySelector(s);
    const check=(ok,label)=>{if(!ok)throw Error(label);};
    const select=m=>$('.glass-view-tab[data-mode="'+m+'"]').click();
    const send=data=>host.setOutputTelemetry({activeOversampling:2,...data});
    select('led');
    const needle=$('#needle-l');
    const idle=needle.style.transform;
    const first={leftPeak:1,rightPeak:0,leftRms:.1,rightRms:.01,midiActivity:'Ch 1 test'};
    send(first);
    check(needle.style.transform===idle,'Hidden needle changed');
    check($('#large-led-l').querySelectorAll('.on').length===22,'Full peak');
    check($('#large-led-r').querySelectorAll('.on').length===0,'Silent channel');
    const watcher=new MutationObserver(()=>{});
    watcher.observe(host.shadowRoot,{subtree:true,attributes:true,characterData:true,childList:true});
    send(first);
    check(!watcher.takeRecords().length,'Repeated levels rewrote the display');
    watcher.disconnect();
    select('needle');
    check(needle.style.transform.includes('rotate('),'Missing latest RMS');
    const angle=needle.style.transform;
    send({leftPeak:.5,leftRms:1,clips:15,preMasterLeft:1,preMasterRight:.5});
    check(needle.style.transform!==angle,'Active needle did not move');
    check($('#db-l').textContent==='0.0','Hidden LED text changed');
    check($('#clip-reset').textContent==='OUTPUT CLIP · PRE-MASTER CLIP','Clip bits lost');
    check($('#clip-reset').title.endsWith('0.0 dBFS / -6.0 dBFS'),'Clip levels lost');
    select('led');
    check($('#db-l').textContent==='-6.0','Stale peak on return');
    host.showParameter('TEST',1);
    send({leftPeak:.25,clips:0,midiActivity:'Ch 2 test'});
    check($('#db-l').textContent==='-6.0' && $('#clip-reset').hidden,'Parameter overlay');
    $('[data-page="MIDI"]').click();
    check($('#glass-midi-activity').textContent==='Ch 2 test','Stale MIDI on open');
    $('[data-page="MIDI"]').click();
  });
  await page.waitForFunction(()=>window.prophecyGlass.shadowRoot.querySelector('#db-l').textContent==='-12.0',
    null,{timeout:5000});
  // Simulate a host that accepts the requested bounds, then one that refuses.
  await page.evaluate(() => document.fonts.ready);
  const requested = () => page.evaluate(() => window.__nativeEvents.filter(e=>e.name==='prophecyResize').at(-1).payload);
  const assertFlushPanels = () => page.evaluate(() => {
    const host=document.querySelector('prophecy-glass-panel');
    const left=host.shadowRoot.querySelector('.hardware').getBoundingClientRect();
    const right=document.querySelector('.right-synth').getBoundingClientRect();
    return Math.abs(left.top-right.top)<1 && Math.abs(left.bottom-right.bottom)<1;
  });
  assert.ok(await assertFlushPanels(),'Closed chassis panels must share top and bottom');
  const compact = await requested();
  assert.equal(compact.character,false);
  assert.equal(compact.mode,'');
  await page.setViewportSize({width:1670,height:compact.height});
  await page.click('#arp-advanced-btn');
  await page.waitForFunction(h=>window.__nativeEvents.filter(e=>e.name==='prophecyResize').at(-1).payload.height>h,compact.height);
  const expanded = await requested();
  assert.ok(await assertFlushPanels(),'Expanded chassis panels must share top and bottom');
  await page.setViewportSize({width:1670,height:expanded.height});
  assert.ok(await page.locator('#seq-advanced').evaluate(e=>e.getBoundingClientRect().bottom<=innerHeight));
  assert.ok(await page.evaluate(()=>document.fonts.check('12px Panel') &&
    getComputedStyle(document.querySelector('.right-synth')).backgroundImage.includes('data:image/png;base64,')));
  await page.setViewportSize({width:1670,height:800});
  await page.evaluate(()=>window.scrollTo(0,document.documentElement.scrollHeight));
  assert.ok(await page.locator('#seq-advanced').evaluate(e=>e.getBoundingClientRect().bottom<=innerHeight));
  await page.evaluate(()=>window.scrollTo(0,0));
  await page.click('#arp-advanced-btn');
  await page.waitForFunction(h=>window.__nativeEvents.filter(e=>e.name==='prophecyResize').at(-1).payload.height===h,compact.height);
  await page.setViewportSize({width:2100,height:1000});

  await page.evaluate(() => {
    window.__nativeListeners.prophecyHostState({
      wrapper_oversampling: 2/3, wrapper_midi_input_channel: 3/16,
    });
    window.__nativeListeners.prophecyTelemetry({ clips: 12, activeOversampling: 2, leftPeak: 0 });
  });
  assert.equal(await glass.locator('#clip-reset').textContent(), 'PRE-MASTER CLIP');
  assert.equal(await glass.locator('#clip-reset').isVisible(), true);
  await glass.locator('#clip-reset').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e => e.name === 'prophecyResetClips')), true);
  await glass.locator('[data-page="MENU"]').click();
  assert.equal(await glass.locator('#glass-quality').inputValue(), '2');
  assert.match(await glass.locator('#glass-active-quality').textContent(), /Active: 2×.*4×/);
  await glass.locator('[data-page="MIDI"]').click();
  assert.equal(await glass.locator('#glass-menu').isVisible(), false);
  assert.equal(await glass.locator('#glass-midi-channel').inputValue(), '3');
  await glass.locator('#glass-midi-channel').selectOption('5');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'wrapper_midi_input_channel' && e.payload.value === 5/16)), true);
  await glass.locator('[data-page="MIDI"]').click();
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  assert.equal(await page.locator('.program-panel .knob-slot').count(), 35);
  assert.equal(await page.locator('.program-panel .tactile-btn').count(), 30);
  assert.equal(await page.locator('body').evaluate(el => el.classList.contains('juce-hosted')), true);
  assert.equal(await page.evaluate(() => window.__nativeEvents.filter(e => e.name === 'prophecyParameter').length), 0,
    'Creating Character knobs must not write parameter defaults to the host');
  assert.equal(await page.locator('[data-param="character_rotary_mix"]').inputValue(), '750');
  assert.equal(await page.locator('[data-param="character_neon_output"]').inputValue(), '417');
  const autoLevel = page.locator('.character-auto-level');
  assert.equal(await autoLevel.getAttribute('aria-pressed'), 'false');
  await autoLevel.evaluate(button => button.click());
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_auto_level' && e.payload.value === 1)), true);
  await page.evaluate(() => window.__nativeListeners.prophecyHostState({character_auto_level: 0}));
  assert.equal(await autoLevel.getAttribute('aria-pressed'), 'false');

  // Host changes must update UI without being echoed back as parameter edits.
  const hostResult = await page.evaluate(() => {
    window.__nativeEvents.length = 0;
    window.__nativeListeners.prophecyHostState({
      nrpn_0000: 0.8, nrpn_0002: 0.4, nrpn_0160: 0,
      character_tube_drive: 0.65, character_spring_decay: 0.72,
      character_bypass: 0, character_type: 0, character_custom_type: 0
    });
    return {
      knob: document.querySelector('.program-panel [data-param-id=nrpn_0000]').dataset.val,
      character: document.querySelector('.knob-slot[data-param-id=character_tube_drive]').dataset.val,
      echoed: window.__nativeEvents.filter(e => e.name === 'prophecyParameter').length
    };
  });
  assert.equal(hostResult.knob, '80.00');
  assert.equal(hostResult.character, '65.00');
  assert.equal(hostResult.echoed, 0, 'Host state was echoed back to the DAW');
  await page.evaluate(() => {
    window.__nativeEvents.length = 0;
    window.__nativeListeners.prophecyHostState({character_neon_folds: .8, character_ferro_cutoff: .2});
  });
  assert.equal(await page.locator('.character-fx[data-character-type="5"] .character-main-knob .knob-val').nth(1).textContent(), '80%');
  assert.equal(await page.locator('.character-fx[data-character-type="4"] .character-main-knob .knob-val').first().textContent(), '20%');
  assert.equal(await page.evaluate(() => window.__nativeEvents.filter(e => e.name === 'prophecyParameter').length), 0);
  // A preset load updates many knobs. It must NOT display the final knob
  // (typically Character MIX) as if the user had manually edited it.
  const glassModeBeforePreset = await page.locator('prophecy-glass-panel #display-mode-name').textContent();
  await page.evaluate(() => window.__nativeListeners.prophecyHostState({
    character_spring_mix: 0.35, character_tube_mix: 0.35, nrpn_0000: 0.5
  }));
  assert.equal(await page.locator('prophecy-glass-panel #display-mode-name').textContent(),
    glassModeBeforePreset, 'Preset state hydration must not trigger parameter feedback');

  // Real arpeggiator button dispatches a host parameter, not a demo-only state.
  await page.locator('#arp-on-btn').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'nrpn_0160')), true);

  // Character is single-device: Spring selection changes the actual custom type.
  await page.locator('#ana').click();
  assert.equal((await requested()).mode,'analog');
  // A pending FX packet must never create a canvas in the hidden drawer.
  const fxCanvases = page.locator('.character-window canvas.character-visual');
  const initialCount = await fxCanvases.count();
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:1, characterActive:true, characterInput:.2
  }));
  assert.equal(await fxCanvases.count(),initialCount);
  const analog = page.locator('.analog-behavior');
  assert.equal(await page.locator('.analog-behavior + .fxTitle').count(), 1);
  assert.deepEqual(await analog.locator(':scope > .character-main-knobs [data-analog]').evaluateAll(
    nodes=>nodes.map(n=>n.dataset.analog)), ['analog_drift','analog_sag','analog_warmth']);
  const power = analog.locator('button');
  assert.equal(await power.textContent(), 'OFF');
  await power.click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'analog_enabled' && e.payload.value === 1)), true);
  assert.equal(await analog.locator('details').evaluate(el=>el.open),true);
  const recovery = analog.locator('[data-analog="analog_recovery"]');
  const supply = analog.locator('.supply');
  await page.evaluate(()=>window.__nativeListeners.prophecyTelemetry({analogDrop:.75,analogActive:5,analogDrift:[1,0,-1],characterActive:false}));
  assert.equal(await supply.getAttribute('aria-valuenow'),'50');
  assert.equal(await analog.locator('.voice.live').count(),2);
  const sag = analog.locator('[data-analog="analog_sag"]');
  await sag.press('Home');
  assert.equal(await analog.locator('.sag-note').isVisible(),true);
  await sag.press('End');
  assert.equal(await analog.locator('.sag-note').isVisible(),false);
  await recovery.press('End');
  assert.equal(await glass.locator('#parameter-value').textContent(),'900ms');
  assert.equal(await glass.locator('#parameter-title').textContent(),'RECOVERY');
  assert.equal(await recovery.getAttribute('aria-valuetext'), '900 ms');
  await page.evaluate(() => {
    window.__nativeEvents.length=0;
    window.__nativeListeners.prophecyHostState({analog_enabled:0,analog_recovery:.5});
  });
  assert.equal(await recovery.getAttribute('aria-valuetext'), '500 ms');
  assert.equal(await supply.getAttribute('aria-valuenow'),'100');
  assert.equal(await glass.locator('#parameter-value').textContent(),'900ms');
  assert.equal(await power.textContent(), 'OFF');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e=>e.name==='prophecyParameter')), false);
  await page.locator('#fx').click();
  assert.equal(await analog.isVisible(),false);
  assert.equal((await requested()).mode,'fx');
  await page.locator('#fx').click();
  assert.equal((await requested()).mode,'');
  await page.locator('#fx').click();
  assert.equal((await requested()).mode,'fx');
  await page.locator('.character-device-picker [data-character-type="3"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_custom_type'
      && Math.abs(e.payload.value - 0.5) < 1e-6)), true);

  assert.equal(await page.locator('.character-voice-button').count(), 0);
  await page.evaluate(() => window.__nativeListeners.prophecyHostState({ character_spring_tension: .72 }));
  assert.equal(await page.locator('.knob-slot[data-param-id="character_spring_tension"]').getAttribute('data-val'), '72.00');
  // Native Character is a one-device insert: Tube, then Spring, then bypass.
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('.character-device-picker [data-character-type="1"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_type' && e.payload.value === 1)), true);
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_custom_type' && e.payload.value === 0)), true);
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('.character-device-picker [data-character-type="3"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_custom_type' && e.payload.value === .5)), true);
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('.char-active .char-head button').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_bypass' && e.payload.value === 1)), true);
  await page.locator('.character-device-picker [data-character-type="2"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_custom_type' && e.payload.value === .25)), true);
  await page.locator('.character-fx.generic[data-character-type="2"] [data-param="character_plasma_drive"]').evaluate(el=>{
    el.value='800';el.dispatchEvent(new Event('input',{bubbles:true}));
  });
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_plasma_drive' && e.payload.value === .8)), true);
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('[data-param="character_plasma_drive"]').focus();
  await page.keyboard.press('ArrowRight');
  assert.equal(await page.evaluate(() => ['begin','end'].every(phase => window.__nativeEvents.some(e =>
    e.name === 'prophecyGesture' && e.payload.id === 'character_plasma_drive' && e.payload.phase === phase))), true,
    'Keyboard edits must delimit host automation gestures');
  assert.equal(await page.locator('.character-fx.char-active').count(), 1,
    'Only one Character FX device may be displayed as active');
  const characterMeter = page.locator('.character-signal-meter');
  const selectFx=async t=>page.locator('.character-device-picker [data-character-type="'+t+'"]').click();
  await selectFx(1);
  for(const on of [true,false]){
    await page.evaluate(active=>window.__nativeListeners.prophecyTelemetry({
      characterType:1,characterActive:active,characterInput:.125
    }),on);
    assert.equal(await page.locator('.character-fx.tube .signal-glow').evaluate(el=>Number(el.style.opacity)),on ? .175 : 0);
    assert.equal(await page.locator('.character-fx.tube canvas.character-visual').count(),0);
    assert.equal(await characterMeter.locator('i').evaluate(el=>el.style.transform),on?'scaleX(0.5)':'scaleX(0)');
  }
  {
  const monitor=page.locator('.tube-monitor');
  const scope=page.locator('.tube .tm-switch');
  const display=monitor.locator('.tm-display');
  const snapshot=()=>display.locator('canvas').evaluate(el=>el.toDataURL());
  const glass=await monitor.boundingBox();
  assert.ok((await scope.boundingBox()).y>=glass.y+glass.height-1);
  await scope.click();
  const flat=await snapshot();
  await page.evaluate(()=>{
    const tubeTrace=[];
    for(let n=0;n<600;n++){
      const x=.31*Math.sin(n*.064)+.07*Math.sin(n*.128);
      tubeTrace.push(x,.29*Math.tanh(5*x+.25*x*x));
    }
    window.__nativeListeners.prophecyTelemetry({characterType:1,characterActive:true,characterInput:.31,
      tubeTrace,characterDevice:[.23,.26,1.25,2,1,1.65,.48,1.06]});
  });
  assert.notEqual(await snapshot(),flat);
  assert.deepEqual(await page.locator('.tm-delta b').allTextContents(),['+2.2','-3.2','+0.3']);
  if(process.env.CI)await page.locator('.character-fx.tube').screenshot({path:'sockets/Tube-scope.png'});
  await display.click();
  const held=await snapshot();
  const bypass=()=>page.evaluate(()=>window.__nativeListeners.prophecyTelemetry({characterType:1,characterActive:false}));
  await bypass();
  assert.equal(await snapshot(),held);
  await display.press('Space');
  await bypass();
  assert.equal(await snapshot(),flat);
  await scope.click();
  assert.equal(await display.isVisible(),false);
  assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecyTubeScope')
    .map(e=>e.payload.active)),[true,false,true,false]);
  if(process.env.CI)await page.locator(".character-fx.tube").screenshot({path:"sockets/Tube-panel.png"});
  }
  for(const [type,name] of [[1,'Tube'],[3,'Spring'],[4,'Ferro']]){
    await selectFx(type);
    const socket=page.locator('.character-fx.char-active .character-window');
    assert.equal(await socket.evaluate(el=>getComputedStyle(el,'::before').maskComposite.split(',')[0]),'exclude');
    for(const active of [false,true]){
      await page.evaluate(async ([characterType,characterActive])=>{
        for(let i=0;i<12;i++){
          window.__nativeListeners.prophecyTelemetry({characterType,characterActive,characterInput:.125,
            characterChange:.15,characterDevice:[0,0,.09,.06,.04,750,.17,0]});
          await new Promise(resolve=>setTimeout(resolve,30));
        }
      },[type,active]);
      if(type===3){
        assert.equal(await socket.locator('canvas').count(),0);
        assert.equal(await socket.evaluate(el=>getComputedStyle(el.firstElementChild).filter===
          getComputedStyle(el.querySelector('.character-spring-coils')).filter),true);
      }
      if(process.env.CI)await socket.screenshot({path:'sockets/'+name+(active?'-on':'-off')+'.png'});
    }
  }
  await selectFx(2);
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:2, characterActive:true, characterInput:.02, characterDevice:[.5]
  }));
  assert.equal(await characterMeter.locator('span').textContent(), 'CONDUCTION');
  assert.equal(await characterMeter.locator('i').evaluate(el => el.style.width), '50%');
  await page.locator('.character-device-picker [data-character-type="5"]').click();
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:5, characterActive:true, characterInput:.1,
    characterDevice:[0,0,0,0,0,0,0,.25], characterWetTrace:[-.1,.1]
  }));
  assert.equal(await characterMeter.locator('span').textContent(), 'FOLDING');
  assert.equal(await characterMeter.locator('i').evaluate(el => el.style.transform), 'scaleX(0.25)');
  const glow=page.locator('.character-fx.char-active .signal-glow');
  assert.equal(await glow.count(),1);
  assert.ok(Math.abs(await glow.evaluate(el=>Number(el.style.opacity))-.14)<1e-6);
  const neonScope = page.locator('prophec-neon-screen');
  const neonHasTrace = () => neonScope.evaluate(el => {
    const canvas = el.shadowRoot.querySelector('canvas');
    if (!canvas.width || !canvas.height) return false;
    return canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data.some(Boolean);
  });
  await page.waitForFunction(() => {
    const canvas = document.querySelector('prophec-neon-screen')?.shadowRoot?.querySelector('canvas');
    return canvas && canvas.width > 0 && canvas.height > 0 &&
      canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data.some(Boolean);
  });
  assert.equal(await neonHasTrace(), true);
  assert.equal(await neonScope.locator('canvas').count(), 1);
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:2, characterActive:true, characterInput:.1, characterWetTrace:[-.1,.1]
  }));
  assert.equal(await neonHasTrace(), false, 'Neon must ignore telemetry from another effect');
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:5, characterActive:true, characterInput:.1, characterWetTrace:[-.1,.1]
  }));
  assert.equal(await neonHasTrace(), true);
  await page.locator('.character-fx.char-active .character-device-on').click();
  assert.equal(await neonHasTrace(), false, 'Bypass should clear the trace immediately');
  await page.locator('.character-fx.char-active .character-device-on').click();
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    characterType:5, characterActive:false, characterDevice:[0,0,0,0,0,0,0,.25]
  }));
  assert.equal(await characterMeter.locator('i').evaluate(el => el.getBoundingClientRect().width), 0);
  assert.equal(await glow.evaluate(el=>Number(el.style.opacity)),0);
  assert.equal(await neonScope.evaluate(el=>Number(el.shadowRoot.querySelector('.rim-light').style.opacity)),0);
  await page.locator('#character-position').selectOption('1');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_position' && e.payload.value === 1)), true);
  await page.locator('#character-plasma-mode').selectOption('1');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_plasma_mode' && e.payload.value === 1)), true);
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('.character-device-picker [data-character-type="6"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_rotary_enable' && e.payload.value === 1)), true);
  assert.equal(await page.locator('.character-fx.rotary').isVisible(), true);
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({characterType:6,characterActive:true,characterInput:.1,rotaryHorn:.2,rotaryDrum:.8,characterDevice:[]}));
  assert.equal(await page.locator('.character-fx.rotary canvas.character-visual').count(), 1);
  await page.locator('[data-param="character_rotary_motion"]').evaluate(el => { el.value='700'; el.dispatchEvent(new Event('input',{bubbles:true})); });
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'character_rotary_motion' && e.payload.value === .7)), true);
  assert.equal(await page.locator('#reset-btn').isDisabled(), true);

  // Glass preset navigation must reach native library, not rotate demo names.
  await page.locator('prophecy-glass-panel #next').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetNavigate' && e.payload.delta === 1)), true);
  await page.evaluate(() => window.__nativeListeners.prophecyPresetState({
    name: 'HOST PRESET TEST', index: 2, total: 50
  }));
  assert.equal(await page.locator('prophecy-glass-panel #preset-name').textContent(), 'HOST PRESET TEST');

  // Native library must populate the approved full-height drawer and distinguish selection from load.
  assert.equal(await page.locator('#v3-preset-drawer').count(), 1);
  await page.locator('prophecy-glass-panel .capacitive[data-page="PRESETS"]').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetCatalogRequest')), true);
  await page.locator('#g-manage').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetManage')), true);
  await page.evaluate(() => window.__nativeListeners.prophecyPresetCatalog([
    { id: 'factory-1', name: 'REAL BRASS', category: 'Auto / Brass', bank: 'Factory', source: 'FACTORY', favorite: false, bankNumber: 0, program: 0 },
    { id: 'factory-2', name: 'REAL ORGAN', category: 'Auto / Organ', bank: 'Factory', source: 'FACTORY', favorite: true, bankNumber: 0, program: 1 },
    { id: 'user-1', name: 'USER BASS', category: 'Auto / Bass', bank: 'User', source: 'USER', favorite: false, bankNumber: 0, program: 2 }
  ]));
  assert.equal(await page.locator('#v3-preset-drawer').getAttribute('aria-hidden'), 'false');
  // A restore may arrive after the catalog. A dirty update must preserve browsing.
  await page.evaluate(() => window.__nativeListeners.prophecyPresetState({
    id:'factory-2', name:'REAL ORGAN', index:1, total:3, dirty:true
  }));
  assert.equal(await page.locator('#g-list .selected .name').textContent(), 'REAL ORGAN');
  assert.equal(await page.locator('prophecy-glass-panel #preset-name').textContent(), 'REAL ORGAN *');
  await page.locator('#g-list .grow').first().click();
  await page.evaluate(() => window.__nativeListeners.prophecyPresetState({
    id:'factory-2', name:'REAL ORGAN', index:1, total:3, dirty:false
  }));
  assert.equal(await page.locator('#g-list .selected .name').textContent(), 'REAL BRASS');
  assert.equal(await page.locator('prophecy-glass-panel #preset-name').textContent(), 'REAL ORGAN');
  const glassPlane = await page.evaluate(() => {
    const chassis=document.querySelector('.synth-chassis');
    const hardware=document.querySelector('prophecy-glass-panel').shadowRoot.querySelector('.hardware');
    const drawer=document.getElementById('v3-preset-drawer');
    const shared=getComputedStyle(chassis,'::after');
    const hw=hardware.getBoundingClientRect();
    const rect=chassis.getBoundingClientRect();
    return {visible:shared.content!=='none',top:parseFloat(shared.top),left:parseFloat(shared.left),
      width:parseFloat(shared.width),right:drawer.offsetLeft+drawer.offsetWidth,
      hostTop:hw.top-rect.top,hostLeft:hw.left-rect.left,
      glassBackground:getComputedStyle(hardware.querySelector('.glass')).backgroundImage};
  });
  assert.equal(glassPlane.visible,true,'Shared glass plane must exist');
  assert.ok(Math.abs(glassPlane.top-glassPlane.hostTop-11)<1,'Shared glass must align to left inset');
  assert.ok(Math.abs(glassPlane.left-glassPlane.hostLeft-11)<1,'Shared glass must align to left inset');
  assert.ok(Math.abs(glassPlane.width-(glassPlane.right-glassPlane.hostLeft-22))<1,
    'One continuous inner frame must extend from left hardware to drawer right edge');
  assert.equal(glassPlane.glassBackground,'none','Independent glass gradient must be removed');
  assert.equal(await page.locator('#g-list .grow').count(), 3);
  const loadButton = page.locator('#g-load');
  assert.equal(await loadButton.isEnabled(), true);
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('#g-search').fill('organ');
  assert.equal(await page.locator('#g-list .grow').count(), 1);
  assert.equal(await loadButton.isDisabled(), true);
  await loadButton.evaluate(button => button.dispatchEvent(new MouseEvent('click', {bubbles:true})));
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e => e.name === 'prophecyPresetLoad')), false);
  await page.locator('#g-search').fill('');
  assert.equal(await loadButton.isEnabled(), true);
  await page.locator('#g-cats [data-filter="USER"]').click();
  assert.equal(await page.locator('#g-list .grow').count(), 1);
  assert.equal(await loadButton.isDisabled(), true);
  await page.locator('#g-list .grow').first().click();
  assert.equal(await loadButton.isEnabled(), true);
  await page.locator('#g-search').fill('no-such-preset');
  assert.equal(await loadButton.isDisabled(), true);
  await page.locator('#g-search').fill('');
  await page.locator('#g-cats [data-filter="ALL"]').click();
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('#g-list .grow').nth(1).click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e => e.name === 'prophecyPresetLoad')), false);
  await page.locator('#g-load').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetLoad' && e.payload.id === 'factory-2')), true);
  // A single click selects but never loads; a double-click must load the
  // same persistent DOM row (previously replaced during the first click).
  await page.evaluate(() => { window.__nativeEvents.length = 0; });
  await page.locator('#g-list .grow').nth(0).click();
  assert.equal(await page.locator('#g-list .grow').nth(0).getAttribute('aria-selected'), 'true');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetLoad')), false);
  await page.locator('#g-list .grow').nth(0).dblclick();
  assert.equal(await page.evaluate(() => window.__nativeEvents.filter(e =>
    e.name === 'prophecyPresetLoad' && e.payload.id === 'factory-1').length), 1,
    'Double-click must load the selected preset exactly once');
  await page.locator('#g-list .grow').nth(0).locator('.fav').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyPresetFavorite' && e.payload.id === 'factory-1' && e.payload.favorite === true)), true);
  await page.locator('#g-close').click();
  assert.equal(await page.locator('#v3-preset-drawer').getAttribute('aria-hidden'), 'true');

  // The two FX banks share controls but retain independent automation.
  const panelControl=n=>page.locator('.program-panel [data-param-id=nrpn_'+String(n).padStart(4,'0')+']');
  const host=values=>page.evaluate(v=>window.__nativeListeners.prophecyHostState(v),values);
  const clear=()=>page.evaluate(()=>window.__nativeEvents.length=0);
  const writes=()=>page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecyParameter').map(e=>e.payload));
  const fxBank=letter=>page.locator('.program-fx').getByText('FX '+letter,{exact:true}).click();
  const linked=new Set();
  async function collectPanel(){
    const ids=await page.locator('.program-panel [data-param-id]').evaluateAll(nodes=>
      nodes.flatMap(e=>[e.dataset.paramId,e.dataset.modeId].filter(Boolean)));
    for(const id of ids)linked.add(Number(id.slice(5)));
  }
  await collectPanel();
  await clear();
  await host({nrpn_0119:.6,nrpn_0127:6/9,nrpn_0090:1,nrpn_0120:.32,nrpn_0128:.74,
              nrpn_0121:.26,nrpn_0124:.8,nrpn_0132:.1,nrpn_0047:.5,nrpn_0051:1});
  assert.equal(await panelControl(119).innerText(),'CHORUS');
  assert.equal(await panelControl(120).getAttribute('data-val'),'32.00');
  assert.equal(await panelControl(90).locator('[aria-pressed=true]').getAttribute('title'),'Sample & hold');
  await fxBank('B');
  assert.equal(await panelControl(127).innerText(),'HALL');
  assert.equal(await panelControl(128).getAttribute('data-val'),'74.00');
  await collectPanel();
  assert.equal(await panelControl(130).locator('.knob-label').textContent(),'EARLY');
  await host({nrpn_0127:1/9,nrpn_0131:1});
  await collectPanel();
  assert.equal(await panelControl(132).getAttribute('data-val'),'10.00');
  await fxBank('A');
  assert.deepEqual(await writes(),[]);
  await panelControl(119).click();
  assert.deepEqual(await writes(),[{id:'nrpn_0119',value:.8}]);
  await host({nrpn_0119:.2,nrpn_0123:1});
  await collectPanel();
  assert.deepEqual([...linked].sort((a,b)=>a-b),[
    0,1,2,3,4,5,6,7,8,9,10,11,27,28,29,30,31,32,33,45,46,47,48,49,50,51,52,
    62,63,64,66,67,68,69,70,71,77,78,79,80,81,82,88,89,90,91,93,94,95,96,97,98,
    109,110,111,112,113,114,115,119,120,121,122,123,124,127,128,129,130,131,132,
    135,143,144,145,146,147,148,149,156,157,158]);
  await clear();
  await panelControl(124).locator('svg').press('ArrowRight');
  await panelControl(123).click();
  assert.equal(await panelControl(121).getAttribute('data-val'),'26.00');
  assert.deepEqual(await writes(),[{id:'nrpn_0124',value:.9},{id:'nrpn_0123',value:0}]);
  await host({nrpn_0119:.6});
  await clear();
  for(let i=0;i<5;i++)await panelControl(90).locator('button').nth(i).click();
  assert.deepEqual(await writes(),Array.from({length:5},(_,i)=>({id:'nrpn_0090',value:i/4})));
  await host({nrpn_0028:0,nrpn_0157:0,nrpn_0031:1,nrpn_0052:0,nrpn_0048:1});
  await clear();
  await panelControl(29).click({button:'right'});
  await panelControl(156).click({delay:550});
  await panelControl(31).click({button:'right'});
  await panelControl(52).click();
  assert.deepEqual(await writes(),[{id:'nrpn_0028',value:1/3},{id:'nrpn_0157',value:1/6},
      {id:'nrpn_0031',value:11/24},{id:'nrpn_0052',value:1}]);
  assert.equal(await panelControl(48).getAttribute('aria-pressed'),'true');
  const faders=page.locator('.program-panel .rails svg');
  for(const fader of await faders.all())await fader.press('End');
  assert.ok(await page.evaluate(()=>document.querySelector('.rails').getBoundingClientRect().right <
    document.querySelector('.drive .knob-label').getBoundingClientRect().left));
  assert.equal(await page.locator('.program-panel .module').evaluateAll(nodes=>
    nodes.every(e=>e.scrollWidth<=e.clientWidth+3&&e.scrollHeight<=e.clientHeight+3)),true);
  // Arp selector and key tracking must drive native parameter IDs.
  await page.locator('.arp-oled-row .oled-selector').first().click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'nrpn_0161' && e.payload.value === 0.25)), true);
  await panelControl(47).click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name === 'prophecyParameter' && e.payload.id === 'nrpn_0047' && e.payload.value === 1)), true);
  await page.evaluate(() => window.__nativeListeners.prophecyHostState({
    nrpn_0161: 0.75, nrpn_0162: 1, wrapper_clock_source: 0, nrpn_0047: 0.5
  }));
  assert.equal(await page.locator('.arp-oled-row .oled-selector').first().locator('.oled-sel-val').textContent(), 'RANDOM');
  assert.equal(await panelControl(47).locator('.oled-sel-val').textContent(),'HALF');

  // All ten raw divisions must survive automation and be reachable by cycling.
  const division=page.locator('#arp-division');
  const divisions=['1/2','1/4','1/8','1/8D','1/8SW','1/8T','1/16','1/16SW','1/16T','1/32'];
  for (let i=0;i<divisions.length;i++) {
    await page.evaluate(i=>{
      window.__nativeEvents.length=0;
      window.__nativeListeners.prophecyHostState({nrpn_0163:i/9});
    },i);
    assert.equal(await division.locator('.oled-sel-val').textContent(),divisions[i]);
    await division.click();
    assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecyParameter')
      .map(e=>e.payload)),[{id:'nrpn_0163',value:((i+1)%10)/9}]);
  }
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({nrpn_0167:.5}));
  assert.equal(await page.locator('#tempo-display').textContent(),'140 BPM');
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({wrapper_clock_source:1}));
  assert.equal(await page.locator('#tempo-display').textContent(),'MIDI');
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({wrapper_clock_source:0}));

  // Reverse cycle must issue just one complete host gesture, even at wraparound.
  for(const [selector,id,value] of [['#arp-division','nrpn_0163',1],
      ['#arp-clock','wrapper_clock_source',.5],['.program-fx .oled-selector','nrpn_0119',.4]]) {
    await page.evaluate(()=>window.__nativeEvents.length=0);
    await page.locator(selector).first().click({button:'right'});
    assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>
      ['prophecyGesture','prophecyParameter'].includes(e.name)).map(e=>e.payload)),
      [{id,phase:'begin'},{id,value},{id,phase:'end'}]);
    await page.locator(selector).first().click();
  }

  // Six-track/64-step native editor: snapshots are canonical, not demo data.
  assert.equal(await page.evaluate(() => typeof window.__nativeListeners.prophecySequenceState === 'function'), true);
  await page.evaluate(() => window.__nativeListeners.prophecySequenceState({
    tracks:Array.from({length:6},(_,track)=>Array.from({length:64},(_,step)=>({
      note:60+track,velocity:step===0?100:0,flag:false
    })))
  }));
  assert.equal(await page.locator('#step-seq .step-btn').count(),16);
  assert.equal(await page.locator('#step-seq .step-btn').nth(8).isVisible(),true);
  assert.equal(await page.locator('#step-seq .step-btn').first().locator('.step-note').textContent(),'C4');
  const velocity=page.locator('.vel-cell').first();
  await velocity.press('ArrowUp');
  assert.equal(await velocity.getAttribute('aria-valuenow'),'101');
  assert.ok(await velocity.evaluate(el=>el===document.activeElement));
  await page.locator('#seq-vel-track').press('ArrowDown');
  assert.equal(await velocity.getAttribute('aria-valuenow'),'100');
  const pad=page.locator('#step-seq .step-btn').first();
  await pad.scrollIntoViewIfNeeded();
  const box=await pad.boundingBox();
  const x=box.x+box.width/2,y=box.y+box.height/2;
  await page.evaluate(()=>window.__nativeEvents.length=0);
  await page.mouse.move(x,y);
  await page.mouse.down();
  await page.mouse.move(x,y-17,{steps:4});
  await page.mouse.up();
  await page.mouse.move(x,y);
  assert.equal(await pad.locator('.step-note').textContent(),'D4');
  for(const [deltaY,shiftKey] of [[-100,true],[100,false],[100,true],[100,false]])
    await pad.dispatchEvent('wheel',{deltaY,shiftKey});
  assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecySequenceEdit')
    .map(e=>e.payload)),[61,62,74,73,61,60].map(note=>({track:0,step:0,note,velocity:100})));
  await pad.click({button:'right'});
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name==='prophecySequenceEdit' && e.payload.track===0 && e.payload.step===0 &&
    e.payload.note===60 && e.payload.velocity===0)),true);
  await page.locator('#step-seq .step-btn').nth(1).click({button:'right'});
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name==='prophecySequenceEdit' && e.payload.step===1 && e.payload.velocity===96)),true);
  // Explicit value avoids Playwright matching option label "1" (track 1, value 0).
  await page.locator('#native-seq-track').selectOption({value:'1'});
  assert.equal(await page.locator('#step-seq .step-btn').first().locator('.step-note').textContent(),'C#4');
  await page.locator('.seq-page').nth(1).click();
  assert.equal(await page.locator('#step-seq .step-btn').first().locator('.step-index').textContent(),'17');
  await page.locator('#native-seq-play').click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name==='prophecyParameter' && e.payload.id==='runtime_sequence_play' && e.payload.value===1)),true);
  await page.locator('#native-seq-length').fill('32');
  await page.locator('#native-seq-length').dispatchEvent('change');
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name==='prophecyParameter' && e.payload.id==='nrpn_0169' &&
    Math.abs(e.payload.value-31/63)<1e-6)),true);
  await page.evaluate(() => window.__nativeListeners.prophecyHostState({
    runtime_sequence_play:0,nrpn_0169:31/63,arp_step_1:1
  }));
  assert.equal(await page.locator('#native-seq-play').getAttribute('aria-label'),'Play step sequencer');
  assert.equal(await page.locator('#native-seq-length').inputValue(),'32');
  await page.locator('#arp-advanced-btn').click();
  const rhythmOn=page.locator('#arp-rhythm-enable');
  const dials=page.locator('#arp-sliders .arp-panel-dial svg');
  assert.equal(await dials.count(),4);
  await page.evaluate(()=>{
    window.__nativeEvents.length=0;
    window.__nativeListeners.prophecyHostState({arp_character_enabled:0,arp_character_motion:.3,arp_character_rhythm:.5,
      arp_step_1:1,arp_step_2:1,arp_step_3:1,arp_step_4:1,arp_step_5:1,arp_step_6:1,arp_step_7:1,arp_step_8:1});
  });
  assert.equal(await rhythmOn.getAttribute('aria-pressed'),'false');
  assert.equal(await page.evaluate(()=>window.__nativeEvents.some(e=>e.name==='prophecyParameter')),false);
  for(const i of [1,2]){
    await dials.nth(i).dispatchEvent('wheel',{deltaY:-1});
    if(i===1)assert.equal(await page.locator('.arp-panel-family.gate').count(),5);
    assert.equal(await rhythmOn.getAttribute('aria-pressed'),'true');
    await rhythmOn.click();
    assert.equal(await rhythmOn.getAttribute('aria-pressed'),'false');
  }
  assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecyParameter' &&
    e.payload.id==='arp_character_enabled').map(e=>e.payload.value)),[1,0,1,0]);
  for(const [index,max] of [[1,8],[2,100],[3,100]]){
    const dial=dials.nth(index);
    for(const [key,value] of [['Home',0],['ArrowLeft',0],['ArrowUp',1],['End',max],['ArrowRight',max]]){
      await dial.press(key);
      assert.equal(await dial.getAttribute('aria-valuenow'),String(value));
    }
  }
  if(await rhythmOn.getAttribute('aria-pressed')==='true')await rhythmOn.click();
  const bpm=page.locator('#arp-panel-bpm-input');
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({wrapper_clock_source:.5}));
  assert.ok(await bpm.isDisabled());
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({wrapper_clock_source:0}));
  for(const value of ['30','250']){
    await bpm.fill(value);
    await bpm.press('Enter');
    assert.equal(await page.locator('#tempo-display').textContent(),value+' BPM');
  }
  const style=page.locator('#arp_phrase_style'),key=page.locator('#arp_phrase_key'),length=page.locator('#arp_phrase_length');
  assert.ok(await length.isDisabled());
  await style.selectOption('2');
  await key.selectOption('22');
  await length.selectOption('2');
  for(const [id,value] of [['arp_phrase_style',2/3],['arp_phrase_key',22/24],['arp_phrase_length',1]])
    assert.ok(await page.evaluate(([id,value])=>window.__nativeEvents.some(e=>e.name==='prophecyParameter' &&
      e.payload.id===id && Math.abs(e.payload.value-value)<1e-6),[id,value]));
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({arp_phrase_style:1,arp_phrase_key:1/24,arp_phrase_length:.5}));
  assert.equal(await style.inputValue(),'3');
  assert.equal(await key.inputValue(),'1');
  assert.equal(await length.inputValue(),'1');
  const tension=page.locator('#arp-tension');
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({arp_tension:.625}));
  assert.equal(await tension.getAttribute('data-val'),'63');
  await dials.nth(3).dispatchEvent('wheel',{deltaY:-1});
  assert.ok(await page.evaluate(()=>window.__nativeEvents.some(e=>e.name==='prophecyParameter' &&
    e.payload.id==='arp_tension' && Math.abs(e.payload.value-.67)<.001)));
  assert.equal(await page.locator('.seq-arp-character-gates button[data-gate]').count(),8);
  await page.locator('.seq-arp-character-gates button[data-gate]').first().click();
  assert.equal(await page.evaluate(() => window.__nativeEvents.some(e =>
    e.name==='prophecyParameter' && e.payload.id==='arp_step_1')),true);
  await glass.locator('.glass-view-tab[data-mode="led"]').evaluate(el=>el.click());
  await page.evaluate(() => window.__nativeListeners.prophecyTelemetry({
    leftPeak:0.7,rightPeak:0.3,leftRms:0.4,rightRms:0.2,clips:0,
    playStep:2,sequenceStep:17
  }));
  assert.equal(await page.locator('prophecy-glass-panel #db-l').textContent(),'-3.1');
  assert.equal(await page.locator('#step-seq .step-btn').nth(1).getAttribute('class').then(s=>s.includes('playhead')),true);
  // Parameter feedback overlays the live meters briefly; verify the automatic return.
  await page.waitForFunction(() => document.querySelector('prophecy-glass-panel')?.shadowRoot
    ?.getElementById('display-mode-name')?.textContent === 'STEREO · PEAK METERS', { timeout: 4000 });

  // Every main dial and mixer fader must delimit both wheel and double-click writes.
  const badGestures=await page.evaluate(()=>{
    const failures=[];
    const controls=[...document.querySelectorAll('.program-panel svg.p-knob, .program-panel svg.p-fader, .character-fx .knob-slot[data-param-id] svg.p-knob')];
    if(controls.length!==45)failures.push('control count '+controls.length);
    for(const el of controls)for(const event of [new KeyboardEvent('keydown',{key:'ArrowRight',bubbles:true}),new WheelEvent('wheel',{bubbles:true,deltaY:-1}),new MouseEvent('dblclick',{bubbles:true})]){
      window.__nativeEvents.length=0;
      el.dispatchEvent(event);
      const edits=window.__nativeEvents.filter(e=>['prophecyGesture','prophecyParameter'].includes(e.name));
      if(edits.map(e=>e.payload.phase||'write').join('/')!=='begin/write/end' ||
         new Set(edits.map(e=>e.payload.id)).size!==1)failures.push(event.type+JSON.stringify(edits));
    }
    return failures;
  });
  assert.deepEqual(badGestures,[]);
  assert.deepEqual(errors, [], 'JavaScript runtime errors detected');
  const pattern = async last => page.evaluate(last => window.__nativeListeners.prophecySequenceState({
    tracks:Array.from({length:6},(_,track)=>Array.from({length:64},(_,i)=>({
      note:60,velocity:last>=0 && ((track===0 && i===0)||(track===5 && i===last))?100:0,flag:false
    })))
  }),last);
  const fit=page.locator('#seq-fit');
  const position=page.locator('#seq-position');
  await pattern(3);
  await page.evaluate(()=>{
    window.__nativeListeners.prophecyHostState({nrpn_0169:1,runtime_sequence_play:1});
    window.__nativeListeners.prophecyTelemetry({sequenceStep:17});
  });
  assert.equal(await position.textContent(),'18/64 · NEXT +47');
  assert.equal(await fit.textContent(),'FIT 04');
  assert.equal(await page.locator('.seq-page.playing-page').getAttribute('data-page'),'1');
  await fit.click();
  assert.equal(await page.locator('#native-seq-length').inputValue(),'4');
  assert.ok(await page.evaluate(()=>window.__nativeEvents.some(e=>e.name==='prophecyParameter' &&
    e.payload.id==='nrpn_0169' && Math.abs(e.payload.value-3/63)<1e-6)));
  await page.locator('.seq-page').first().click();
  assert.equal(await page.locator('#step-seq .outside-loop').count(),12);
  assert.ok(await fit.isDisabled());
  await page.evaluate(()=>window.__nativeListeners.prophecyTelemetry({sequenceStep:3}));
  assert.equal(await position.textContent(),'04/04 · NOTE');
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({nrpn_0169:1}));
  assert.equal(await page.locator('#step-seq .outside-loop').count(),0);
  await pattern(-1);
  assert.ok(await fit.isDisabled());
  assert.match(await position.textContent(),/EMPTY/);
  // Every device has one bypass and a keyboard-accessible two-position lever.
  assert.equal(await page.locator('#char-global-on').count(),0);
  for(let type=1;type<=6;type++){
    await page.locator('.character-device-picker [data-character-type="'+type+'"]').click();
    const card=page.locator('.character-fx.char-active');
    const on=card.locator('.char-head button'),details=card.locator('details.tube-advanced');
    assert.equal(await on.getAttribute('aria-pressed'),'true');
    await page.evaluate(()=>window.__nativeEvents.length=0);
    await on.click();
    assert.equal(await on.getAttribute('aria-pressed'),'false');
    await on.click();
    assert.deepEqual(await page.evaluate(()=>window.__nativeEvents.filter(e=>e.name==='prophecyParameter')
      .map(e=>[e.payload.id,e.payload.value])),[['character_bypass',1],['character_bypass',0]]);
    const summary=details.locator('summary'),lever=summary.locator('.advanced-lever');
    if(await details.evaluate(e=>e.open))await summary.click();
    await summary.click();
    await page.waitForFunction(()=>getComputedStyle(document.querySelector('.char-active .advanced-lever')).backgroundPositionX==='-288px');
    assert.ok(await details.evaluate(e=>e.open));
    const layout=await details.evaluate(e=>{
      const controls=[...e.querySelectorAll('.character-advanced-control')].map(n=>n.getBoundingClientRect());
      return {count:controls.length, columns:new Set(controls.map(r=>Math.round(r.left))).size,
        rows:new Set(controls.map(r=>Math.round(r.bottom))).size};
    });
    assert.ok(layout.count>=2 && layout.columns>=2 && layout.rows<=2,
      'Advanced controls must occupy compact horizontal rows: '+JSON.stringify({type,...layout}));
    await summary.press('Enter');
    assert.ok(!await details.evaluate(e=>e.open));
    assert.equal(await lever.count(),1);
  }
  const rotor=page.locator('.rotary canvas.character-visual');
  const tick=(active,angle)=>page.evaluate(([active,angle])=>window.__nativeListeners.prophecyTelemetry({
    characterType:6,characterActive:active,rotaryHorn:angle,rotaryDrum:angle,characterInput:.1
  }),[active,angle]);
  const pixels=()=>rotor.evaluate(e=>e.toDataURL());
  // Simulate opening a dry preset before any live frame was drawn.
  await rotor.evaluate(e=>e.remove());
  await tick(false,0);
  assert.ok((await pixels()).length>10000);
  await tick(true,.15);
  const lit=await pixels();
  await tick(false,.45);
  assert.ok(await pixels()===lit);
  assert.equal(await rotor.evaluate(e=>Number(e.style.opacity)),.76);
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({character_bypass:1}));
  await tick(false,.6);
  assert.ok(await pixels()===lit);
  assert.equal(await rotor.evaluate(e=>Number(e.style.opacity)),.42);
  await page.evaluate(()=>window.__nativeListeners.prophecyHostState({character_bypass:0}));
  await tick(true,.75);
  assert.ok(await pixels()!==lit);
  assert.equal(await rotor.evaluate(e=>Number(e.style.opacity)),1);
  // Closing the panel stops visual work, including any in-flight full packet.
  // Meter updates continue, and reopening must not send a bypass edit.
  await page.evaluate(()=>{ window.__nativeEvents.length=0; });
  await page.locator('#fx').click();
  assert.equal((await requested()).character,false);
  const frozen=await pixels();
  const hiddenWrites=await page.evaluate(()=>{
    const observer=new MutationObserver(()=>{});
    observer.observe(document.querySelector('#character-panel'),
      {subtree:true,childList:true,attributes:true,characterData:true});
    window.__nativeListeners.prophecyTelemetry({characterType:6,characterActive:true,
      characterInput:.2,rotaryHorn:.85,rotaryDrum:.95});
    window.__nativeListeners.prophecyTelemetry({leftPeak:.5,rightPeak:.25,clips:1});
    const count=observer.takeRecords().length;
    observer.disconnect();
    return count;
  });
  assert.equal(hiddenWrites,0);
  assert.equal(await pixels(),frozen);
  assert.equal(await glass.locator('#db-l').textContent(),'-6.0');
  assert.equal(await glass.locator('#clip-reset').textContent(),'OUTPUT CLIP');
  await page.locator('#fx').click();
  assert.equal((await requested()).character,true);
  await tick(true,.35);
  assert.notEqual(await pixels(),frozen);
  assert.equal(await page.evaluate(()=>window.__nativeEvents.some(e=>
    e.name==='prophecyParameter' && e.payload.id==='character_bypass')),false);
  assert.deepEqual(errors,[]);
  console.log('PASS: hosted HTML, 6x64 sequence editing, Character single-device, presets and native bridge');
} finally {
  await browser.close();
}
