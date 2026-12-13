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
      meter.setAttribute('aria-valuenow', String(Math.round(100*level)));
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
      if (section.dataset.on === 'true' && Number.isFinite(data?.analogDrop)) supply(data.analogDrop);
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
        size:index < 3 ? 40 : 36, label:label.toUpperCase(), value:initial,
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
