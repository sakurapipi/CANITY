"""Verify explicitly assigned LAN/Online wire message IDs across registered headers."""
from pathlib import Path
import re
def check(root):
    values={};names={}
    for header in sorted((root/'include/network').glob('*.h')):
        code=re.sub(r'/\*.*?\*/|//[^\n]*','',header.read_text(encoding='utf8'),flags=re.S)
        for name,value in re.findall(r'\b(NET_(?:O?MSG)_[A-Z_0-9]+)\s*=\s*(0[xX][0-9a-fA-F]+|\d+)\b',code):
            v=int(value,0);kind=name.split('_',2)[1]
            if not 0<v<=255:raise ValueError(f'{header.name}: {name}={v} is not a wire message byte')
            if (kind,v) in values and values[kind,v]!=name:raise ValueError(f'{header.name}: duplicate {kind} {v}: {name} and {values[kind,v]}')
            if name in names and names[name]!=v:raise ValueError(f'{header.name}: conflicting definitions for {name}')
            names[name]=v;values[kind,v]=name
    if 'NET_OMSG_VOICE_FRAME' not in names or 'NET_MSG_ACK' not in names:raise ValueError('incomplete network protocol registry')
    return len(names)
if __name__=='__main__':print('EXPLICIT_MESSAGE_IDS',check(Path(__file__).resolve().parents[1]))
