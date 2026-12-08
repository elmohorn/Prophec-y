(() => {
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
