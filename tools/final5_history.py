from final5_qa import *
q=t/'../audit_results/Closeout93/full'
for name in ['station','map','orders','combat','legacy','facility','torch','rescue']:
 if a.only and name not in a.only:continue
 src=next(x for x in [q/dir/(name+'.c') for dir in ('current','updated','diag')] if x.exists())
 for i in range(3 if name=='torch' else 1):
  label='hist-'+name+str(i)
  d=Path(tempfile.mkdtemp(prefix=label,dir=qa))
  try:
   exe=cc(label,src,server=name=='rescue',rename=False,wrap={'station':'PlatFocused PlatShowCursor PlatSetCapture PlatSetCursorPos','orders':'PlatFocused PlatShowCursor PlatSetCapture PlatSetCursorPos','map':'PlatFocused PlatKeyDown PlatShowCursor PlatMinimized'}.get(name,''),flat=name=='torch' and i==0)
   p=subprocess.run([exe,*([str(i)] if name=='torch' else [])],cwd=d,env=dict(isolate(d),CANITY_PLAN20_PROFILE='1',CANITY_DEPTH_MODE='combine' if i==2 else 'cpu'),capture_output=True,timeout=400)
   (qa/(label+'.log')).write_bytes(p.stdout+p.stderr)
   print(label,p.returncode,(p.stdout+p.stderr)[-170:],flush=True)
  except Exception as ex:print(label,str(ex)[:90],flush=True)
