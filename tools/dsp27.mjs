// Playwright serializes this function into a disposable WebView. Preserve the
// real DOM classes and all native messages, including audio parameter updates.
export function isolate(mode){
  const panel=document.querySelector('#character-panel');
  const glass=window.prophecyGlass;
  const scope=document.querySelector('prophec-neon-screen');
  const stats=window.dsp27={meter:0,trace:0,fx:0,skipped:0,hidden:0};
  const ready=()=>window.measuredUpdates>=5;
  const alternate=()=>mode==='half' && window.measuredUpdates%2===1;
  const classes=panel.classList;
  const contains=classes.contains.bind(classes);
  // The two Character display listeners check this token before drawing.
  // No attribute is changed, so the panel stays laid out and visible.
  classes.contains=function(name){
    if(name==='is-hidden' && ready() && !contains(name)){
      if(mode==='static'||mode==='still'||alternate()){
        ++stats.skipped;
        return true;
      }
      ++stats.fx;
    }
    return contains(name);
  };
  const output=glass.setOutputTelemetry.bind(glass);
  glass.setOutputTelemetry=function(data){
    if(document.hidden) ++stats.hidden;
    if(ready()){
      if(mode==='still'||alternate()) return;
      ++stats.meter;
    }
    return output(data);
  };
  const trace=scope.setTrace.bind(scope);
  scope.setTrace=function(...args){
    if(ready()){
      if(mode==='noScope') return;
      ++stats.trace;
    }
    return trace(...args);
  };
}
