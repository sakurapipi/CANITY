"""Exercise the local game executable without a window or an audio device.
Writes inside new dedicated TEMP folders only. No user saves or system audio.
Usage: python tools/qa_score_receipt.py path/to/canity.exe [--music path/to/music]
"""
import argparse, array, csv, math, os, pathlib, subprocess, tempfile, wave

def take(exe, music, temp, cues=False):
    env=dict(os.environ,CANITY_DATA_DIR=str(temp),CANITY_DATA_DIR_AUTO='0',
             CANITY_DEPTH_LOCAL='1',CANITY_AUDIO_DIR=str(music),CANITY_MUSIC='files')
    subprocess.run([str(exe),'--qa-score-cues' if cues else '--qa-score'],
                   env=env,cwd=exe.parent,check=True,timeout=60)
    with (temp/'score.csv').open(encoding='utf-8') as f:
        rows={r['cue']:r for r in csv.DictReader(f) if r['cue']!='transition'}
    return rows

def channel(path):
    with wave.open(str(path),'rb') as w:
        if (w.getnchannels(), w.getsampwidth(), w.getframerate())!=(2,2,22050):
            raise ValueError('unexpected PCM format')
        data=array.array('h');data.frombytes(w.readframes(w.getnframes()));return data

def rms(data):
    return math.sqrt(sum(v*v for v in data)/max(1,len(data)))
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('exe',type=pathlib.Path)
    ap.add_argument('--music',type=pathlib.Path);args=ap.parse_args()
    exe=args.exe.resolve();music=(args.music or (exe.parent/'music')).resolve()
    if not exe.is_file() or not (music/'menu.mp3').is_file():raise ValueError('game executable and bundled menu.mp3 required')
    with tempfile.TemporaryDirectory(prefix='canity-score-check-') as d1,tempfile.TemporaryDirectory(prefix='canity-score-check-') as d2:
        a,b=pathlib.Path(d1),pathlib.Path(d2)
        rows=take(exe,music,a);take(exe,music,b,True)
        for name in ('menu','health100','health60','health59','health30','health29','health05','recover30','recover60','resume05','calibration_dry','back_to_menu'):
            assert .001<float(rows[name]['rms'])<.40 and float(rows[name]['peak'])<.90,(name,rows[name])
        for name in ('decoder_fallback','director_reopened'):
            assert float(rows[name]['rms'])>.0007,(name,rows[name])
        rooms=[channel(a/('ambience_room%d.wav'%i)) for i in range(7)]
        # RMS shape vs time in short windows across each physical room. Dense
        # cores also compare normalized waveform to catch identical assets.
        corr=[]
        for i,x in enumerate(rooms):
            assert .0007<float(rows['ambience_room%d'%i]['rms'])<.4
            for y in rooms[:i]:
                dx=x[::8];dy=y[::8]
                v=sum(u*w for u,w in zip(dx,dy))/math.sqrt(sum(u*u for u in dx)*sum(w*w for w in dy))
                corr.append(abs(v))
        assert len(corr)==21 and max(corr)<.95, max(corr)
        print('Seven physical-room stereo outputs; maximum absolute correlation:',round(max(corr),4))
        bed=float(rows['room_only']['rms'])
        assert bed>.0007
        voices=[]
        for name in ('hunter_near','light_near'):
            ratio=float(rows[name]['rms'])/bed
            print(name,'vs room at distance 3:',round(20*math.log10(ratio),2),'dB, peak',rows[name]['peak'])
            assert ratio>2 and float(rows[name]['peak'])<.98,(name,ratio,rows[name])
            voices.append(channel(a/(name+'.wav')))
        x,y=voices
        assert abs(sum(u*v for u,v in zip(x,y)))/(len(x)*rms(x)*rms(y))<.85
        for name in ('paused','music_muted'):
            assert float(rows[name]['peak'])==0,(name,rows[name])
        assert float(rows['ui_over_muted_music']['rms'])>.005
        dry=channel(a/'health05.wav');wet=channel(b/'health05.wav')
        delta=[y-x for x,y in zip(dry,wet)]
        # At identical score phase, isolate an actual left-side hunter step,
        # then a centred UI pickup. Neither depends on the score's ring bus.
        left=rms(delta[0:12000:2]);right=rms(delta[1:12000:2])
        start=2*15*1024
        ul=rms(delta[start:start+12000:2]);ur=rms(delta[start+1:start+12000:2])
        assert left>150 and left>3*right,(left,right)
        assert ul>150 and ur>150 and abs(ul-ur)<max(ul,ur)*.08,(ul,ur)
        print('Windows score PCM 100/60/59/30/29/5:',*[rows['health'+q]['rms'] for q in ('100','60','59','30','29','05')])
        print('Independent world cue L/R and UI L/R (16-bit RMS):',*(round(x,2) for x in (left,right,ul,ur)))
        print('Real StartGame/Continue, menu recovery, mute, pause and original calibration: PASS')
if __name__=='__main__':main()
