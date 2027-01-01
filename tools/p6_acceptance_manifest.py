"""Assemble local P6 release guard from actual frozen gate reports.
No auto-pass: item statuses must be individually adjudicated against evidence."""
import argparse,csv,hashlib,json
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--sha',required=True);p.add_argument('--native',type=Path,required=True)
p.add_argument('--retained-native',type=Path,required=True);p.add_argument('--retained-web',type=Path,required=True)
p.add_argument('--p4-cold',type=Path,required=True);p.add_argument('--p5-cold',type=Path,required=True);p.add_argument('--cold-gate',type=Path,required=True)
p.add_argument('--item-ledger',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
p.add_argument('--parity-native',type=Path,required=True);p.add_argument('--parity-cold',type=Path,required=True);p.add_argument('--parity-cold-proof',type=Path,required=True)
p.add_argument('--build-receipt',type=Path,required=True);p.add_argument('--parity-web-positive',type=Path,action='append',required=True);p.add_argument('--parity-web-protected',type=Path,action='append',required=True)
a=p.parse_args()
def read(path):return json.loads(path.read_text(encoding='utf8'))
def digest(path):return hashlib.file_digest(path.open('rb'),'sha256').hexdigest()
native=read(a.native)
ng=bool(native.get('passed') and native.get('acceptance_tests_run') and native.get('embed_music') and
        native.get('stages') and all(x['returncode']==0 for x in native['stages']))
def gate(path,expected):
 v=read(path)
 if v.get('git')!=a.sha:raise SystemExit('Gate revision mismatch: '+str(path))
 by={x['group']:x for x in v['groups']}
 if set(by)!=set(expected) or len(v['groups'])!=len(expected):raise SystemExit('Missing/duplicate gate groups: '+str(path))
 return {'passed':sum(x['returncode']==0 for x in by.values()),'total':len(expected)}
rn=gate(a.retained_native,['run_p5_safety','run_growth_p5_target','run_cart260_target','p5input','p5world','p5walk','shelf','facilities','ui','growthUI','facilities-old','shelf-old'])
rw=gate(a.retained_web,['chrome-profile','chrome-single','chrome-wheel','msedge-profile','msedge-single','msedge-wheel','input','mute','rooms'])
cg=gate(a.cold_gate,['p4-cold','p5-states'])
cold=[]
for path,count in [(a.p4_cold,10),(a.p5_cold,8)]:
 rows=read(path)['rows']
 if len(rows)!=count:raise SystemExit('Missing historical save rows: '+str(path))
 cold+=rows
ch={'passed':sum(bool(x['pass'] and x.get('unchanged_original') and len(x['cold'])==3 and all(y['exit']==0 for y in x['cold'])) for x in cold),'total':18}
rows=list(csv.DictReader(a.item_ledger.open(encoding='utf-8-sig',newline='')))
ids={x['id'] for x in rows}
if len(rows)!=40 or len(ids)!=40 or len({x[:5] for x in ids})!=36:raise SystemExit('Original IDs/subconditions missing')
blockers=[x['id'] for x in rows if x['status'] not in ('pass','verified-with-limit','not-applicable') or not x['evidence_boundary'].strip()]
if not ng:blockers.append('native-main')
if rn['passed']!=12:blockers.append('retained-native')
if rw['passed']!=9:blockers.append('retained-web')
if ch['passed']!=18 or cg['passed']!=2:blockers.append('historical-save')
# New regional interactions are required, not an informal screenshot-only gate.
parity_expected={'flight-matrix','flight-wall','entry-write','entry-read','maze-write','maze-read','seal-write','seal-read','effect','player','visual-cpu','visual-combine','visual-portable','owner-success','owner-rollback','owner-epoch-0','owner-epoch-1','owner-epoch-2','mixed-0','mixed-1','mixed-2'}
pr=read(a.parity_native)
if pr.get('git')!=a.sha:raise SystemExit('Parity target revision mismatch')
by={q['case']:q for q in pr['groups']}
if set(by)!=parity_expected or len(pr['groups'])!=len(parity_expected):raise SystemExit('Missing/duplicate native parity groups')
for q in pr['groups']:
 if digest(Path(q['log']))!=q['log_sha']:raise SystemExit('Parity target log changed: '+q['case'])
pn={'passed':sum(q['returncode']==0 for q in pr['groups']),'total':len(parity_expected)}
if pn['passed']!=pn['total']:blockers.append('native-parity')
build=read(a.build_receipt);cp=read(a.parity_cold_proof);pc=read(a.parity_cold)
if build.get('git')!=a.sha or build.get('diagnostic') or not build.get('full_native_regression_pass'):raise SystemExit('Final same-source build receipt required')
if cp.get('git')!=a.sha or cp.get('receipt_sha256')!=digest(a.parity_cold) or cp.get('compile_profile_sha256')!=build.get('native_compile_profile_sha256') or cp.get('source_objects_verified') is not True or cp.get('rows')!=len(pc):raise SystemExit('Parity cold native provenance mismatch')
counts={'cold_roundtrip':0,'protected_fault':0,'live_external_protection':0}
for q in pc:
 mode=q['mode']
 if mode not in counts:raise SystemExit('Unknown parity cold case')
 ok=q['returncode']==0 and q.get('sourceUnchanged') is True
 if mode=='cold_roundtrip':ok=ok and q.get('wireBytesUnchanged') is True
 else:ok=ok and q.get('primaryUnchanged') is True and q.get('backupUnchanged') is True
 if ok:counts[mode]+=1
# Six genuine save snapshots, each read twice; malformed and late external
# records cover both new sidecars. Native Heart cases are retained separately.
if len(pc)<35 or sum(counts.values())!=len(pc) or counts['cold_roundtrip']<12 or counts['protected_fault']<21 or counts['live_external_protection']<2:blockers.append('parity-cold')
# Both actual browser brands must exercise positive and invalid imports on the
# exact packaged standalone file, not a previous same-generation candidate.
html=[v for k,v in build['artifacts'].items() if Path(k.replace('\\','/')).name=='standalone.html']
if len(html)!=1:raise SystemExit('Unexpected standalone file inventory')
web_parity={};channels={'chrome','msedge'}
for label,paths in [('positive',a.parity_web_positive),('protected',a.parity_web_protected)]:
 values=[read(path) for path in paths]
 if len(values)!=2 or {x.get('channel') for x in values}!=channels:raise SystemExit('Both exact browser channel receipts required: '+label)
 for w in values:
  if w.get('htmlSHA')!=html[0]:raise SystemExit('Parity browser standalone SHA mismatch')
  if label=='positive':
   ok=len(w['rows'])>=3 and all(x['status']=='PASS' and x['exactPortableExport'] and x['continueReloadTwice'] and x['sourceUnchanged'] and not x['pageErrors'] for x in w['rows'])
  else:
   ok=len(w['rows'])>=34 and w['status']=='PASS' and w['checkpointUnchanged'] and w['continuedReadyTwice'] and not w['pageErrors'] and all(x['protected'] and x['sourceUnchanged'] for x in w['rows'])
  web_parity[label+'-'+w['channel']]={'cases':len(w['rows']),'passed':bool(ok)}
  if not ok:blockers.append('parity-web-'+label+'-'+w['channel'])
v=dict(git=a.sha,native_main_pass=ng,retained_native=rn,retained_web=rw,historical_cold=ch,parity_native=pn,parity_cold=counts,parity_web=web_parity,item_ledger=rows,open_blockers=blockers,
       evidence_sha={name:digest(q) for name,q in {'native':a.native,'retained_native':a.retained_native,'retained_web':a.retained_web,'cold_p4':a.p4_cold,'cold_p5':a.p5_cold,'cold_gate':a.cold_gate,'items':a.item_ledger,'parity_native':a.parity_native,'parity_cold':a.parity_cold,'parity_cold_proof':a.parity_cold_proof,'build_receipt':a.build_receipt,**{'parity_web_positive_'+str(i):p for i,p in enumerate(a.parity_web_positive)},**{'parity_web_protected_'+str(i):p for i,p in enumerate(a.parity_web_protected)}}.items()})
a.out.write_text(json.dumps(v,ensure_ascii=False,indent=2),encoding='utf8')
print('Release guard:',len(blockers),'blockers',rn,rw,ch)
raise SystemExit(bool(blockers))
