"""T11 native game I/O in disposable profiles. Never inspect a live profile."""
import os,sys,subprocess,shutil,tempfile,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
EXE=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'work/codex-build/test_env_p1_save.exe'
EXE=EXE.resolve()
def fnv(data):
    h=2166136261
    for b in data:h=((h^b)*16777619)&0xffffffff
    return h
def change(buf,mutation='legacy'):
    magic,ver,stamp,_,_=struct.unpack_from('<IIIII',buf)
    payload=buf[20:]; v,n,res=struct.unpack_from('<III',payload);at=12+n*8;out=[]
    for i in range(n):
        id,sv,k=struct.unpack_from('<HHI',payload,12+i*8);body=bytearray(payload[at:at+k]);at+=k
        if id==0x15:
            head=len(body)-struct.unpack_from('<I',body,12)[0]*struct.unpack_from('<I',body,16)[0]
            if mutation=='legacy':continue
            if mutation=='key':struct.pack_into('<I',body,20,(struct.unpack_from('<I',body,20)[0]+1)&0xffffffff)
            if mutation=='smoke':struct.pack_into('<f',body,44,2.125)
            if mutation=='rail':
                carts=[i for i in range((len(body)-head)//160) if struct.unpack_from('<I',body,head+i*160+24*4)[0]==3]
                assert carts;struct.pack_into('<f',body,head+carts[0]*160+5*4,.5)
            if mutation=='position':struct.pack_into('<f',body,head+3*4,-.5)
            if mutation=='duplicate':struct.pack_into('<I',body,head+160,struct.unpack_from('<I',body,head)[0])
            if mutation=='range':struct.pack_into('<I',body,head+15*4,300)
            struct.pack_into('<I',body,40,fnv(body[44:]))
        out.append((id,sv,body))
    assert at==len(payload)
    payload=struct.pack('<III',v,len(out),res)+b''.join(struct.pack('<HHI',i,s,len(b)) for i,s,b in out)+b''.join(b for _,_,b in out)
    return struct.pack('<IIIII',magic,ver,stamp,fnv(payload),len(payload))+payload
def stage(folder,mode):
    e=dict(os.environ,CANITY_DATA_DIR=str(folder),CANITY_DATA_DIR_AUTO='0',CANITY_DEPTH_LOCAL='1',
           CANITY_PLAN20_PROFILE='0',LOCALAPPDATA=str(folder),APPDATA=str(folder),TEMP=str(folder),TMP=str(folder))
    subprocess.run([str(EXE),mode],env=e,cwd=str(folder),check=True)
with tempfile.TemporaryDirectory(prefix='p1-save-proof-') as name:
    base=Path(name);d=base/'valid';d.mkdir();stage(d,'write');slot=d/'canity0.sav';initial=slot.read_bytes()
    stage(d,'profile')
    for _ in range(10):stage(d,'cold')
    for mode in ['legacy','duplicate','key','range','smoke','rail','position']:
        d=base/mode;d.mkdir();slot=d/'canity0.sav';sample=change(initial,mode);slot.write_bytes(sample)
        stage(d,'old' if mode=='legacy' else 'bad')
        if mode!='legacy':assert slot.read_bytes()==sample
    print('T11 PASS: ten independent cold Continue sessions; active and pending profiles; unextended legacy migration; protected originals byte-identical for six malformed records.')
