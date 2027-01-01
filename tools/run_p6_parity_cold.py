"""Cold native parity checkpoints and protected corruptions.
Inputs must be actual isolated local-flight/effect fixtures from gameplay tests.
No input file modified. Each case gets a new disposable profile and good backup.
"""
import argparse,hashlib,json,os,shutil,struct,subprocess,tempfile
from pathlib import Path
FLIGHT,EFFECT=0x1c,0x1d
CANDIDATE,SCHEMA,DUPLICATE=-13,-9,-2

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def decode(raw):
    magic,ver,stamp,checksum,length=struct.unpack_from('<IIIII',raw)
    cv,n,res=struct.unpack_from('<III',raw,20)
    rec=[];at=32+8*n
    for i in range(n):
        cid,schema,size=struct.unpack_from('<HHI',raw,32+i*8)
        rec.append((cid,schema,raw[at:at+size]));at+=size
    assert at==len(raw) and length==len(raw)-20
    return magic,ver,stamp,cv,res,rec

def encode(header,records):
    magic,ver,stamp,cv,res,_=header
    payload=struct.pack('<III',cv,len(records),res)+b''.join(struct.pack('<HHI',i,s,len(b)) for i,s,b in records)+b''.join(b for _,_,b in records)
    h=2166136261
    for v in payload:h=((h^v)*16777619)&0xffffffff
    return struct.pack('<IIIII',magic,ver,stamp,h,len(payload))+payload

def mutate(raw,cid,case):
    header=decode(raw);records=[];seen=False
    for id,schema,body in header[-1]:
        if id!=cid:records.append((id,schema,body));continue
        seen=True;b=bytearray(body)
        if case=='schema':schema+=1
        elif case=='truncated':b=b[:-1]
        elif case=='version':struct.pack_into('<I',b,0,99)
        elif case=='floor':struct.pack_into('<I',b,4,struct.unpack_from('<I',b,4)[0]+1)
        elif case=='seed':struct.pack_into('<I',b,8,struct.unpack_from('<I',b,8)[0]^1)
        elif case=='region':struct.pack_into('<I',b,12,1)
        elif case=='unknown':
            if cid==FLIGHT:
                slot=next(i for i in range(4) if struct.unpack_from('<I',b,16+i*48)[0]);struct.pack_into('<I',b,20+slot*48,99)
            else:
                # Unknown code is invalid even when replacing an inactive slot.
                struct.pack_into('<I',b,16,99)
        elif case=='nonfinite':
            if cid==FLIGHT:
                slot=next(i for i in range(4) if struct.unpack_from('<I',b,16+i*48)[0]);struct.pack_into('<I',b,28+slot*48,0x7fc00000)
            else:struct.pack_into('<I',b,608,0x7fc00000) # first contact float, even without a zone
        elif case=='role':
            assert cid==EFFECT
            oldrole=struct.unpack_from('<I',b,464)[0];assert oldrole in (1,2)
            struct.pack_into('<I',b,464,3-oldrole)
        elif case=='solid':
            if cid==FLIGHT:
                slot=next(i for i in range(4) if struct.unpack_from('<I',b,16+i*48)[0]);struct.pack_into('<ff',b,28+slot*48,2.5,1.2)
            else:
                zone=next((i for i in range(16) if struct.unpack_from('<I',b,16+i*28)[0]),None)
                if zone is not None:struct.pack_into('<ff',b,24+zone*28,2.5,1.2)
                elif struct.unpack_from('<I',b,464)[0]:struct.pack_into('<ff',b,480,2.5,1.2)
                else:
                    assert struct.unpack_from('<I',b,592)[0]
                    struct.pack_into('<ff',b,596,2.5,1.2)
        elif case=='duplicate':records.append((id,schema,body))
        else:raise ValueError(case)
        records.append((id,schema,bytes(b)))
    assert seen
    return encode(header,records)

def main():
    p=argparse.ArgumentParser();p.add_argument('--exe',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
    p.add_argument('--fixture',type=Path,action='append',required=True);p.add_argument('--legacy',type=Path,required=True);p.add_argument('--strict-geometry',action='store_true');a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True);out=a.out.resolve();exe=a.exe.resolve()
    def run(slot,*args):
        env=dict(os.environ);env.update({k:str(slot) for k in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')});env.update(CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',CANITY_PLAN20_PROFILE='1')
        r=subprocess.run([exe,*map(str,args)],cwd=slot,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
        return r.returncode,r.stdout.decode('utf8','replace').strip()
    rows=[];kinds={}
    for source in a.fixture+[a.legacy]:
        source=source.resolve();raw=source.read_bytes();before=sha(source);slots={cid:body for cid,_,body in decode(raw)[-1] if cid in (FLIGHT,EFFECT)}
        islegacy=source==a.legacy.resolve();assert bool(slots)!=islegacy,(source,slots)
        slot=Path(tempfile.mkdtemp(prefix='roundtrip-',dir=out));dest=slot/'canity-p20-0.sav';dest.write_bytes(raw)
        for cycle in (1,2):
            ret,log=run(slot,'legacy' if islegacy else 'roundtrip')
            actual={cid:body for cid,_,body in decode(dest.read_bytes())[-1] if cid in (FLIGHT,EFFECT)}
            assert ret==0 and actual==slots, (source,cycle,ret,log)
            assert sha(source)==before
            row=dict(mode='cold_legacy' if islegacy else 'cold_roundtrip',source=str(source),cycle=cycle,returncode=ret,sourceUnchanged=True,wireBytesUnchanged=True,log=log);rows.append(row);print(row,flush=True)
        for cid in slots:kinds.setdefault(cid,source)
    assert set(kinds)=={FLIGHT,EFFECT},'need real flight AND real effect checkpoint'
    for cid,source in kinds.items():
        raw=source.read_bytes();original=sha(source)
        faults=[('schema',SCHEMA),('truncated',CANDIDATE),('version',CANDIDATE),('floor',CANDIDATE),('seed',CANDIDATE),('region',CANDIDATE),('unknown',CANDIDATE),('nonfinite',CANDIDATE),('duplicate',DUPLICATE)]
        if a.strict_geometry:
            faults.append(('solid',CANDIDATE))
            if cid==EFFECT:
                active=next(b for k,_,b in decode(raw)[-1] if k==EFFECT)
                if struct.unpack_from('<I',active,464)[0] in (1,2):faults.append(('role',CANDIDATE))
        for case,status in faults:
            damaged=mutate(raw,cid,case);slot=Path(tempfile.mkdtemp(prefix=f'fault-{cid:x}-{case}-',dir=out));dest=slot/'canity-p20-0.sav';backup=slot/'canity-p20-0.sav.bak'
            dest.write_bytes(damaged);backup.write_bytes(raw);ret,log=run(slot,'invalid',status)
            assert ret==0 and dest.read_bytes()==damaged and backup.read_bytes()==raw and sha(source)==original,(cid,case,ret,log)
            row=dict(mode='protected_fault',chunk=cid,case=case,returncode=ret,primaryUnchanged=True,backupUnchanged=True,sourceUnchanged=True,log=log,file=str(dest));rows.append(row);print(row,flush=True)
        # A different local restore may land while a valid session is open.
        # Prove both independent new record IDs trigger the live write guard.
        good=a.legacy.resolve().read_bytes();damaged=mutate(raw,cid,'unknown')
        slot=Path(tempfile.mkdtemp(prefix=f'live-external-{cid:x}-',dir=out));dest=slot/'canity-p20-0.sav';backup=slot/'canity-p20-0.sav.bak'
        dest.write_bytes(good);backup.write_bytes(good);(slot/'external.sav').write_bytes(damaged);ret,log=run(slot,'external',CANDIDATE)
        assert ret==0 and dest.read_bytes()==damaged and backup.read_bytes()==good and sha(source)==original,(cid,ret,log)
        row=dict(mode='live_external_protection',chunk=cid,returncode=ret,primaryUnchanged=True,backupUnchanged=True,sourceUnchanged=True,log=log);rows.append(row);print(row,flush=True)
    (out/'receipt.json').write_text(json.dumps(rows,indent=2),'utf8')
    print(len(rows),'actual fresh-process parity save/restore/protection scenarios passed')
if __name__=='__main__':main()
