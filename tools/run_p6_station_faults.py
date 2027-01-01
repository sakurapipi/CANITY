"""Directed P6 station wire fault matrix. Provide an executable linked with
tests/test_p6_station_faults.c and genuine isolated ENTRY/READY saves.
Sources remain untouched; the output tree retains all injected copies/receipts."""
import argparse, hashlib, json, os, re, struct, subprocess, tempfile
from pathlib import Path
def fault(raw,kind,wrong,off):
    magic,ver,stamp,_,_=struct.unpack_from('<IIIII',raw);cv,n,res=struct.unpack_from('<III',raw,20)
    desc=[];bodies=[];at=32+n*8;seen=False
    posx,posy,mapoff,air,airy,blobsize=off
    for i in range(n):
        cid,schema,sz=struct.unpack_from('<HHI',raw,32+i*8);b=bytearray(raw[at:at+sz]);at+=sz
        if cid==0x18:
            seen=True
            if kind=='missing_station':continue
            if kind=='wrong_deck':struct.pack_into('<ii',b,24,*wrong)
            if kind=='absent_east':struct.pack_into('<ii',b,24,-1,-1)
            if kind=='foreign_occupant_ready':struct.pack_into('<Ifffff',b,48,1,2.5,2.5,0,0,2)
            if kind=='outside_cabin_v':struct.pack_into('<f',b,36,3.9)
            if kind=='region_phase':struct.pack_into('<I',b,12,0);b[32:40]=b'\0'*8;b[48:]=b'\0'*(len(b)-48)
            if kind=='nan_cabin_u':struct.pack_into('<I',b,32,0x7fc00000)
            if kind=='wrong_floor':struct.pack_into('<I',b,8,struct.unpack_from('<I',b,8)[0]+1)
            if kind=='outside_map':struct.pack_into('<i',b,24,36)
        if cid==255:
            assert len(b)==blobsize
            if kind=='wrong_anchor':
                assert struct.unpack_from('<i',b,mapoff+4*37)[0]==0
                assert (int(struct.unpack_from('<f',b,posx)[0]),int(struct.unpack_from('<f',b,posy)[0]))!=(1,1)
                struct.pack_into('<f',b,posx,1.5);struct.pack_into('<f',b,posy,1.5)
            if kind=='outside_cabin_v':struct.pack_into('<f',b,air+airy,3.9)
            if kind=='raw_without_station':return bytes(b)
        desc.append(struct.pack('<HHI',cid,schema,len(b)));bodies.append(b)
    assert seen and at==len(raw)
    payload=struct.pack('<III',cv,len(desc),res)+b''.join(desc)+b''.join(bodies)
    h=2166136261
    for v in payload:h=((h^v)*16777619)&0xffffffff
    return struct.pack('<IIIII',magic,ver,stamp,h,len(payload))+payload
def main():
    p=argparse.ArgumentParser();p.add_argument('--exe',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
    p.add_argument('--entry',type=Path,required=True);p.add_argument('--ready',type=Path,required=True);a=p.parse_args()
    out=a.out.resolve();out.mkdir(exist_ok=True,parents=True);exe=a.exe.resolve()
    def run(root,mode):
        env=dict(os.environ);env.update({k:str(root) for k in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')})
        env.update(CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',CANITY_PLAN20_PROFILE='1')
        r=subprocess.run([exe,mode],cwd=root,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
        return r.returncode,r.stdout.decode('utf8','replace').strip()
    generated=Path(tempfile.mkdtemp(prefix='generated-F3-',dir=out))
    ret,text=run(generated,'offsets');assert ret==0;text=text.splitlines()[-1];offsets=tuple(int(x) for x in text.split())
    ret,text=run(generated,'write');assert ret==0,text
    m=re.search(r'wrong-door (\d+) (\d+) admitted=(\d+) floor3 seed(-?\d+)',text);assert m,text
    wrong=(int(m[1]),int(m[2]));assert m[3]=='0',text
    f3=generated/'canity-p20-0.sav';entry=a.entry.resolve();ready=a.ready.resolve()
    rows=[]
    for case,src in [('wrong_deck',f3),('missing_station',f3),('raw_without_station',f3),('absent_east',f3),('wrong_anchor',entry),
                     ('foreign_occupant_ready',ready),('outside_cabin_v',entry),('region_phase',entry),('nan_cabin_u',entry),
                     ('wrong_floor',entry),('outside_map',entry),('transfer',ready)]:
        raw=src.read_bytes();sourceSha=hashlib.sha256(raw).hexdigest();root=Path(tempfile.mkdtemp(prefix='fault-'+case+'-',dir=out))
        dest=root/'canity-p20-0.sav';data=raw if case=='transfer' else fault(raw,case,wrong,offsets);dest.write_bytes(data)
        ret,log=run(root,'transfer' if case=='transfer' else 'invalid')
        verify=None
        if case=='transfer' and ret==0:ret,verify=run(root,'check-ready')
        row=dict(case=case,returncode=ret,sourceUnchanged=hashlib.sha256(src.read_bytes()).hexdigest()==sourceSha,
                 targetUnchanged=dest.read_bytes()==data,log=log,coldVerification=verify,file=str(dest))
        rows.append(row);print(row,flush=True)
    (out/'receipt.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
    assert all(r['returncode']==0 and r['sourceUnchanged'] and (r['targetUnchanged'] or r['case']=='transfer') for r in rows)
if __name__=='__main__':main()
