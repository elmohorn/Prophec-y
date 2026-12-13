(() => {
  function mountAnalog(panel, bridge, backend) {
    const section = document.createElement('section');
    section.className = 'analog-behavior';
    section.innerHTML = `
      <style>
        .analog-behavior{flex:none;padding:9px 0 6px;border-block:1px solid #090a0b;box-shadow:inset 0 1px #ffffff16,0 1px #ffffff16}
        .analog-behavior header,.analog-behavior summary{display:flex;align-items:center;gap:6px;font:400 11px Panel,sans-serif;letter-spacing:.13em;color:#ddd9d6}
        .analog-behavior header{justify-content:space-between;margin-bottom:8px}
        .analog-behavior small{font-size:8px;color:#b0aeac}
        .analog-behavior button{width:42px;font:11px Panel,sans-serif;color:#bbb;background:#17191b;border:1px solid #424348;border-radius:3px;padding:5px;cursor:pointer}
        .analog-behavior button[aria-pressed=true]{border-color:#e44b48;color:#fff;box-shadow:inset 0 0 7px #ff423847}
        .analog-behavior summary{justify-content:center;cursor:pointer;font-size:10px;padding:4px 0}
        .analog-behavior .knob-label{font-size:9px!important}
        .analog-behavior .character-main-knob{display:flex;flex-direction:column;align-items:center;min-width:64px}
        .analog-behavior .character-main-knob:focus-visible{outline:1px solid #e7b487}
      </style>
      <header>ANALOG BEHAVIOR <small>PRE FX</small>
        <button type="button" aria-label="Analog Behavior" class="analog-power" aria-pressed="false">OFF</button>
      </header>
      <div class="character-main-knobs"></div>
      <details><summary><span class="advanced-lever" aria-hidden="true"></span>ADVANCED</summary>
        <div class="character-main-knobs"></div></details>`;
    panel.querySelector('.character-routing').after(section);
    const toggle = section.querySelector('button');
    function power(on) {
      toggle.setAttribute('aria-pressed', String(on));
      toggle.textContent = on ? 'ON' : 'OFF';
    }
    toggle.addEventListener('click', () => {
      const on = toggle.getAttribute('aria-pressed') !== 'true';
      power(on);
      bridge.setNormalized('analog_enabled', Number(on));
    });
    const rows = section.querySelectorAll('.character-main-knobs');
    const sync = new Map();
    const knobs = [
      ['Drift', .35, 'Independent tuning movement per oscillator'],
      ['Coupling', .75, 'How strongly other voices affect this voice'],
      ['Sag', .5, 'Load-dependent tuning, cutoff and saturation'],
      ['Recovery', .5, 'Supply recovery from 100 to 900 ms'],
      ['Warmth', .25, 'Additional filter drive']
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
        slot.setAttribute('aria-valuenow', String(Math.round(v*100)));
        if (id === 'analog_recovery') {
          const ms = Math.round(100+800*v) + ' ms';
          slot.setAttribute('aria-valuetext', ms);
          slot.title = 'Recovery · ' + ms;
        }
      }
      const knob = window.__prophecyHardwareUI.createKnob(slot, {
        customKeys:true, formatValue:id === 'analog_recovery' ? v => Math.round(100+800*v)+' ms' : undefined,
        size:index < 3 ? 40 : 36, label:label.toUpperCase(), value:initial,
        ticks:true, knurled:true, onChange:v => {
          if (updating || bridge.suppress) return;
          display(v);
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
  const devices = ['tube', 'plasma', 'spring', 'ferro', 'neon', 'rotary'];
  function mount() {
    const bridge = window.ProphecYBridge;
    if (!bridge?.enabled) return;
    const backend = window.__JUCE__.backend;
    const style = document.createElement('style');
    style.textContent = `
      .juce-hosted .character-fx .character-window {
        border:0; border-radius:999px; background:transparent; box-shadow:0 2px 3px #050608a6;
      }
      .juce-hosted .character-fx .character-window > img:first-child,
      .juce-hosted .character-fx .character-window > .character-visual,
      .juce-hosted .character-fx .character-window > .character-spring-coils {scale:1.08}
      .juce-hosted .character-fx[data-character-type="4"] .character-window > img,
      .juce-hosted .character-fx[data-character-type="4"] .character-visual {
        scale:1.42; transform-origin:50% 69%;
      }
      .juce-hosted .character-fx[data-character-type="4"] .character-visual {
        transform:scaleY(1.55);transform-origin:50% 77%;filter:brightness(1.4);
      }
      .juce-hosted .character-fx .character-spring-coils {
        mask-image:linear-gradient(90deg,transparent 20%,black 42% 58%,transparent 80%);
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
      if (device !== 'rotary') chamber.append(light);
      if (device === 'tube') light.style.transitionDuration = '280ms';
      panels[index] = {card, light, coil:chamber.querySelector('.character-spring-coils')};
    }
    const panel = document.getElementById('character-panel');
    mountAnalog(panel, bridge, backend);
    let previous = -1;
    backend.addEventListener('prophecyTelemetry', data => {
      if (document.hidden || panel.classList.contains('is-hidden') || data?.characterType == null) return;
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
          if (!active) card.querySelector('.character-window').style.setProperty('--spring-energy','0');
        }
        light.style.opacity = String(Math.min(0.84, Math.sqrt(Math.max(0,power)) * 1.5));
      });
      previous = selected;
    });
  }
  window.addEventListener('DOMContentLoaded', mount, {once:true});
})();
