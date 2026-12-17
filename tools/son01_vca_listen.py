"""Build paired renders with a common gain so amplitude differences survive."""
import base64
import json
import subprocess
import sys
from pathlib import Path
import numpy as np
from son01_ab import decode, SR, rms

CASES=[(146,24,2,'Attack'), (78,16,2,'Decay'), (16,6,15,'Release')]
def build(renderer,folder,target):
    folder.mkdir(parents=True,exist_ok=True)
    bank=Path('plugin/assets/presets/sequential_factory.syx').read_bytes()
    clips=[]
    for number,duration,tail,stage in CASES:
        data=bank[number*1178:(number+1)*1178]
        if len(data)!=1178 or data[4]*100+data[5]!=number:
            raise ValueError(number)
        packed=data[6:-1]
        raw=bytes(v|(((packed[i]>>j)&1)<<7) for i in range(0,len(packed),8)
                  for j,v in enumerate(packed[i+1:i+8]))
        syx=folder/f'{number}.syx'
        syx.write_bytes(data)
        midi=folder/f'{number}.csv'
        midi.write_text(f'time_s,midi_note,velocity_0_to_1,duration_s\n0,60,0.85,{duration}\n')
        pair=[]
        for profile in ['default','tail96']:
            path=folder/f'{number}_{profile}.wav'
            extra=[] if profile=='default' else ['--vca-profile',profile]
            subprocess.run([renderer.resolve(),syx,midi,path,'--tail-seconds',str(tail),
                            '--oversampling','2',*extra],check=True,stdout=subprocess.DEVNULL)
            pair.append(decode(path))
        x=np.stack(pair)
        if not np.isfinite(x).all() or min(map(rms,x))<1e-6 or np.array_equal(x[0],x[1]):
            raise ValueError(number)
        x[:,-2400:]*=np.linspace(1,0,2400)[None,:,None]
        x*=.8/np.max(np.abs(x))
        files=[]
        for y in x:
            mp3=subprocess.check_output(['ffmpeg','-v','error','-f','f32le','-ar',str(SR),'-ac','2',
                '-i','pipe:0','-codec:a','libmp3lame','-b:a','192k','-f','mp3','pipe:1'],input=y.astype('<f4').tobytes())
            files.append('data:audio/mpeg;base64,'+base64.b64encode(mp3).decode())
        clips.append([stage, f"{number:03} · {raw[107:127].decode().strip()}",duration,
                      [raw[i] for i in [36,38,40,42]],*files])
    template=Path(__file__).with_name('son01_vca_player.html').read_text()
    if len(sys.argv)==5:
        fonts=Path(sys.argv[4])
        font=base64.b64encode((fonts/'Inter_400Regular.ttf').read_bytes()).decode()
        license_text=(fonts/'OFL.txt').read_text()
        template=template.replace('<style>', '<!--'+license_text+'--><style>@font-face{font-family:Inter;src:url(data:font/ttf;base64,'+font+')}')
    target.write_text(template.replace('/*CLIPS*/[]',json.dumps(clips)))
if __name__=='__main__':
    build(*map(Path,sys.argv[1:4]))
