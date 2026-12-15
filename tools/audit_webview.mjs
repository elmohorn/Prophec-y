// Run from the repository root with playwright-core installed. The native
// event bridge is simulated. Pass --legacy for the pre-optimization payload.
import { chromium } from 'playwright-core';
import { pathToFileURL } from 'node:url';
import { resolve } from 'node:path';
const combined = process.argv.includes('--combined');
const legacy = process.argv.includes('--legacy');
const executablePath = process.env.CHROME;
const browser = await chromium.launch({
  ...(executablePath ? { executablePath } : { channel: 'chrome' }),
  headless: true,
  args: ['--no-sandbox'],
});
try {
  console.error(browser.version());
  const page = await browser.newPage({ viewport: { width: 2100, height: 1000 } });
  const errors = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  await page.addInitScript({ path: resolve('plugin/ui/web/CharacterVoices.js') });
  await page.addInitScript(() => {
    const listeners = {};
    window.__JUCE__ = {
      backend: {
        addEventListener(name, fn) {
          (listeners[name] ??= []).push(fn);
        },
        emitEvent(name, payload) {
          if (name === 'prophecyReady') window.ready = true;
          if (name === 'prophecyResize') { window.panel = payload.character; window.mode = payload.mode; };
        },
      },
    };
    window.send = (data) => listeners.prophecyTelemetry.forEach((fn) => fn(data));
  });
  await page.goto(pathToFileURL(resolve('plugin/ui/web/ProphecY_v3_0.html')).href);
  await page.waitForFunction(() => window.ready);
  await page.evaluate(() => document.fonts.ready);
  if (process.argv.includes('--rotary')) {
    await page.locator('#fx').click();
    await page.locator('.character-device-picker [data-character-type="6"]').click();
    await page.waitForTimeout(600);
    const batches = await page.evaluate(()=>{
      const data={characterType:6,characterActive:true,characterSampleRate:48000,
        characterChange:.1,characterDevice:Array(8).fill(.1)};
      const times=[];
      for(let i=0;i<35;i++){
        const start=performance.now();
        for(let j=0;j<32;j++){
          const n=i*32+j;
          data.rotaryHorn=(n%113)/113;
          data.rotaryDrum=(n%163)/163;
          data.characterInput=(n%73)/300;
          window.send(data);
        }
        if(i>=5)times.push(1000*(performance.now()-start)/32);
      }
      if(!document.querySelector('.rotary canvas[data-has-rotor]'))throw Error('No rotor');
      return times.sort((a,b)=>a-b);
    });
    console.log([batches[14],batches[28]].join(','));
  } else if (process.argv.includes('--pixels')) {
    await page.locator('#fx').click();
    for (const type of [5, 6]) {
      await page.locator('.character-device-picker [data-character-type="' + type + '"]').click();
      await page.waitForTimeout(600);
      for (let i = 1; i <= 12; i++) {
        const hash = await page.evaluate(
          async ([type, i]) => {
            window.send({
              characterType: type,
              characterActive: true,
              characterInput: i / 60,
              characterChange: 0.1,
              rotaryHorn: i / 13,
              rotaryDrum: i / 19,
              characterDevice: Array(8).fill(i / 15),
              characterWetTrace: Array.from({ length: 32 }, (_, j) => 0.6 * Math.sin(i + j * 0.25)),
            });
            const canvas =
              type === 5
                ? document.querySelector('prophec-neon-screen').shadowRoot.querySelector('canvas')
                : document.querySelector('.rotary canvas.character-visual');
            const pixels = canvas
              .getContext('2d')
              .getImageData(0, 0, canvas.width, canvas.height).data;
            if (!pixels.some(Boolean)) throw Error('Empty frame');
            return Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', pixels)))
              .map((x) => x.toString(16).padStart(2, '0'))
              .join('');
          },
          [type, i],
        );
        console.log(type, i, hash);
      }
    }
  } else {
    const cdp = await page.context().newCDPSession(page);
    await cdp.send('Performance.enable');
    const metrics = async () =>
      Object.fromEntries(
        (await cdp.send('Performance.getMetrics')).metrics.map((m) => [m.name, m.value]),
      );
    console.log(
      'pass,scene,ticks,bytes_per_tick,handler_us,task_pct,frame_p95_ms,panel_mutations,glass_mutations,thread_cpu_pct',
    );
    const devices = ['closed', 'tube', 'plasma', 'spring', 'ferro', 'neon', 'rotary', 'analog'];
    const scenes = devices.flatMap(device => [device, device + '_idle']);
    for (const pass of [1, 2]) {
      for (const scene of pass === 1 ? scenes : [...scenes].reverse()) {
        const device = scene.split('_')[0];
        const mode = device === 'closed' ? '' : device === 'analog' ? 'analog' : 'fx';
        const type = mode === 'fx' ? devices.indexOf(device) : 5;
        if (await page.locator('#fx').getAttribute('aria-expanded') !== 'true')
          await page.locator('#fx').click();
        await page.locator('.character-device-picker [data-character-type="' + type + '"]').click();
        if (!mode) await page.locator('#fx').click();
        if (mode === 'analog') {
          await page.locator('#ana').click();
          const power = page.locator('.analog-power');
          if (await power.getAttribute('aria-pressed') !== 'true') await power.click();
        }
        await page.waitForFunction(({mode, combined}) =>
          window.panel === !!mode && (combined || window.mode === mode), {mode, combined});
        await page.evaluate(
          ({ type, legacy, idle, combined }) => {
            window.tick = (i) => {
              const t = idle ? 0 : i * 0.19,
                v = idle ? 0 : 0.12 + 0.06 * Math.sin(t);
              const d = {
                leftPeak: v,
                rightPeak: v * 0.8,
                leftRms: v * 0.6,
                rightRms: v * 0.5,
                clips: 0,
                activeOversampling: 2,
                preMasterLeft: v * 28,
                preMasterRight: v * 22,
                midiActivity: '',
                playStep: -1,
                sequenceStep: -1,
              };
              if (window.panel && (combined || window.mode === 'analog')) {
                d.analogDrop = v;
                d.analogActive = idle ? 0 : 63;
                d.analogDrift = Array.from({ length: 6 }, (_, j) => v * Math.sin(t + j));
              }
              if (legacy || (window.panel && (combined || window.mode === 'fx'))) {
                Object.assign(d, {
                  characterInput: v,
                  characterChange: v * 0.6,
                  characterActive: !idle,
                  characterType: type,
                  characterSampleRate: 48000,
                  characterDevice: Array.from({ length: 8 }, (_, j) => v * (1 + j * 0.1)),
                });
                if (legacy || type === 6)
                  Object.assign(d, { rotaryHorn: (t * 0.31) % 1, rotaryDrum: (t * 0.13) % 1 });
                if (legacy || (type === 5 && !idle))
                  d.characterWetTrace = Array.from(
                    { length: 32 },
                    (_, j) => v * Math.sin(t + j * 0.25),
                  );
              }
              const bytes = JSON.stringify(d).length,
                start = performance.now();
              window.send(d);
              return [bytes, performance.now() - start];
            };
            for (let i = 0; i < 5; i++) window.tick(i);
          },
          { type, legacy, combined, idle: scene.endsWith('_idle') },
        );
        await page.waitForTimeout(350);
        const a = await metrics();
        const result = await page.evaluate(async () => {
          const counts = [0, 0],
            frames = [];
          const observers = [
            document.querySelector('#character-panel'),
            document.querySelector('prophecy-glass-panel').shadowRoot,
          ].map((el, i) => {
            const o = new MutationObserver((m) => (counts[i] += m.length));
            o.observe(el, {
              attributes: true,
              childList: true,
              subtree: true,
              characterData: true,
            });
            return o;
          });
          let raf,
            last,
            bytes = 0,
            ms = 0,
            n = 0;
          function frame(t) {
            if (last !== undefined) frames.push(t - last);
            last = t;
            raf = requestAnimationFrame(frame);
          }
          raf = requestAnimationFrame(frame);
          await new Promise((done) => {
            const timer = setInterval(() => {
              const [b, m] = window.tick(n++);
              bytes += b;
              ms += m;
              if (n === 60) {
                clearInterval(timer);
                setTimeout(done, 0);
              }
            }, 50);
          });
          cancelAnimationFrame(raf);
          observers.forEach((o) => o.disconnect());
          frames.sort((a, b) => a - b);
          return [
            n,
            Math.round(bytes / n),
            Math.round((ms * 1000) / n),
            frames[Math.ceil(0.95 * frames.length) - 1],
            ...counts,
          ];
        });
        const b = await metrics();
        const task = (100 * (b.TaskDuration - a.TaskDuration)) / (b.Timestamp - a.Timestamp);
        const [n, bytes, us, p95, ...counts] = result;
        const cpu = 100 * (b.ThreadTime - a.ThreadTime) / (b.Timestamp - a.Timestamp);
        console.log(
          [pass, scene, n, bytes, us, task.toFixed(2), p95.toFixed(1), ...counts, Number.isFinite(cpu) ? cpu.toFixed(2) : 'NA'].join(','),
        );
      }
    }
  }
  if (errors.length) throw Error(errors.join('\n'));
} finally {
  await browser.close();
}
