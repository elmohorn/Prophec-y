// One-touch settings use the same normalized parameters as the physical dials.
(() => {
  const voices = [
    ["tube","Velvet Bias",{"drive":0.55,"sag":0.66,"bass":0.54,"middle":0.58,"treble":0.47,"mix":0.74,"output":0.575}],
    ["plasma","Arc Strike",{"mode":1,"drive":0.72,"ignition":0.39,"sustain":0.26,"character":0.68,"tone":0.67,"mix":0.62,"output":0.745}],
    ["spring","Long Wire",{"drive":0.64,"decay":0.76,"tension":0.72,"pickup":0.57,"damping":0.39,"mix":0.46,"output":0.72}],
    ["ferro","Magnetic Sweep",{"cutoff":0.32,"resonance":0.57,"sensitivity":0.82,"response":0.36,"polarity":1,"mix":0.72,"output":0.565}],
    ["neon","Amber Fold",{"drive":0.48,"folds":0.48,"symmetry":0.62,"bias":0.54,"tone":0.68,"mix":0.57,"output":0.3}],
    ["rotary","Fast Cabinet",{"motion":0.71,"speed":1,"wheel_depth":0.68,"mix":0.78,"output":0.49}]
  ];
  function mount() {
    const bridge = window.ProphecYBridge;
    if (!bridge?.enabled) return;
    const backend = window.__JUCE__.backend;
    const style = document.createElement('style');
    style.textContent = `
      .character-voice-button {margin-left:auto;align-self:center;padding:4px 8px;border:1px solid #84683e;
        border-radius:3px;background:linear-gradient(#2d2922,#181713);color:#f0d3a0;
        font:600 9px/1.3 system-ui;letter-spacing:.09em;cursor:pointer}
      .character-voice-button:hover,.character-voice-button:focus-visible {border-color:#e6c58a;color:#fff0ca}
      .character-voice-button:active {background:#56422a}
    `;
    document.head.append(style);
    const panels = [];
    for (const [index, [device, name, settings]] of voices.entries()) {
      const card = document.querySelector('.character-fx.' + device)
        || document.querySelector('.character-fx[data-character-type="' + (index + 1) + '"]');
      const chamber = card?.querySelector('.character-window');
      if (!chamber) continue;
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'character-voice-button';
      button.textContent = name.toUpperCase();
      button.title = 'Apply ' + name + ' voicing';
      button.addEventListener('click', () => {
        document.querySelector('.character-device-picker [data-character-type="' + (index + 1) + '"]')?.click();
        for (const [field, value] of Object.entries(settings)) {
          const id = 'character_' + device + '_' + field;
          bridge.gesture(id, 'begin');
          bridge.setNormalized(id, value);
          bridge.gesture(id, 'end');
        }
      });
      card.querySelector('.char-head').append(button);
      // Local light catches the glass where each mechanism sits.
      const light = document.createElement('div');
      const colors = ['255,132,38','133,179,255','226,175,91','151,215,232','255,167,61','228,182,118'];
      const centers = ['50% 66%','50% 49%','42% 56%','54% 73%','50% 53%','53% 48%'];
      light.style.cssText = 'position:absolute;inset:0;pointer-events:none;mix-blend-mode:screen;opacity:0;transition:opacity 85ms linear;background:radial-gradient(ellipse at ' + centers[index] + ',rgba(' + colors[index] + ',.42),transparent 54%)';
      chamber.append(light);
      if (device === 'tube') light.style.transitionDuration = '280ms';
      panels[index] = {card, light, coil:chamber.querySelector('.character-spring-coils')};
    }
    backend.addEventListener('prophecyTelemetry', data => {
      if (document.hidden) return;
      panels.forEach(({card,light,coil}, index) => {
        const active = data.characterActive && data.characterType === index + 1 && card.classList.contains('char-active');
        const power = active ? Number(data.characterChange || 0) : 0;
        const taps = data.characterDevice || [];
        if (coil) {
          const excitation = active ? Math.min(1, 5 * ((taps[2]||0) + (taps[3]||0))) : 0;
          const phase = performance.now() * .031;
          coil.style.transform = 'skewY(' + (.7 * excitation * Math.sin(phase)) + 'deg) scaleY('
            + (1 + .022 * excitation * Math.cos(phase)) + ')';
          if (!active) card.querySelector('.character-window').style.setProperty('--spring-energy','0');
        }
        if (active && index === 5) {
          const angle = 2 * Math.PI * (data.rotaryHorn || 0);
          light.style.transform = 'translate(' + (12 * Math.cos(angle)) + '%,'
            + (8 * Math.sin(angle)) + '%)';
        }
        light.style.opacity = String(Math.min(0.84, Math.sqrt(Math.max(0,power)) * 1.5));
      });
    });
  }
  window.addEventListener('DOMContentLoaded', mount, {once:true});
})();
