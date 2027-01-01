from final5_qa import *
# Use the original validation sequence, with the local final flags and static network dependencies.
os.environ.update({k:v for k,v in isolate(b/'isolated').items() if k.startswith('CANITY_')});os.environ['CANITY_BUILD_JOBS']='8'
# Keep the compiler / Python installation, not the player's profile.
source=t/'tools/build_validate.py'
s=source.read_text('utf8').replace("libs = ['-lgdi32', '-luser32', '-lwinmm']","libs = "+repr([str(p) for p in libs])).replace("configuration = dict(compiler=", "compile_flags.extend("+repr(cfg['flags'][4:])+")\nconfiguration = dict(compiler=")
exec(compile(s,str(source),'exec'),dict(__file__=str(source),__name__='__main__'))
