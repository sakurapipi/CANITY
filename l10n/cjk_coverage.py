"""CJK atlas coverage shared by Windows and Web builds (standard library only).

Coverage is conservative: every UTF-8 non-ASCII C string literal (including
generated .inc files, adjacent literals, and escapes), glossary translation,
and the existing explicitly required punctuation. Externally supplied strings
(e.g. arbitrary filesystem names) are not a finite authored vocabulary.
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
BASE = 12
SCALES = (1, 2, 3, 4)

# Tokenize comments, C character literals and C string literals before scanning.
# Comments and adjacent strings cannot change which bytes a C literal produces.
TOKENS = re.compile(
    r'/\*[\s\S]*?\*/|//[^\n]*|"(?:[^"\\]|\\[\s\S])*"|\'(?:[^\'\\]|\\[\s\S])*\''
)

def _literal_bytes(s):
    out = bytearray()
    i = 0
    simple = {'a':7,'b':8,'f':12,'n':10,'r':13,'t':9,'v':11,'\\':92,'"':34,"'":39,'?':63}
    while i < len(s):
        c = s[i]
        i += 1
        if c != '\\':
            out.extend(c.encode('utf-8'))
            continue
        if i == len(s):
            break
        c = s[i]
        i += 1
        if c in simple:
            out.append(simple[c])
        elif c in 'uU':
            width = 4 if c == 'u' else 8
            v = int(s[i:i+width],16)
            out.extend(chr(v).encode('utf-8'))
            i += width
        elif c == 'x':
            m = re.match(r'[0-9a-fA-F]+',s[i:])
            if not m:
                raise ValueError('C hex escape without digits')
            out.append(int(m.group(),16) & 255)
            i += len(m.group())
        elif c in '01234567':
            m = re.match(r'[0-7]{1,3}',s[i-1:])
            out.append(int(m.group(),8) & 255)
            i += len(m.group())-1
        elif c != '\n':
            out.extend(c.encode('utf-8'))
    return bytes(out)

def strip_comments_and_collect(text):
    # Preprocessing removes line continuations even before comment handling.
    text = text.replace('\\\n','')
    out = set()
    pending = bytearray()
    previous_end = 0
    for token in TOKENS.finditer(text):
        t = token.group()
        # Flush at a non-whitespace token; allow intervening comments and u8
        # prefix when UTF-8 bytes are split across adjacent C string literals.
        if text[previous_end:token.start()].strip() not in ('','u8') or t.startswith("'"):
            _flush(pending,out)
        previous_end = token.end()
        if t.startswith('"'):
            pending.extend(_literal_bytes(t[1:-1]))
    _flush(pending,out)
    return out

def _flush(pending,out):
    # Native C also carries opaque binary/string byte sequences. Ignore
    # malformed byte sequences here, not a literal U+FFFD replacement char.
    # UTF-8 source files themselves are always decoded with strict errors.
    out.update(c for c in pending.decode('utf-8','ignore') if ord(c)>=128)
    pending.clear()

def required_origins(root=ROOT):
    origins = {}
    for folder in ('src','include'):
        for p in sorted((root/folder).rglob('*')):
            if p.suffix not in ('.c','.h','.inc') or p.name=='cjk_glyphs.c':
                continue
            for c in strip_comments_and_collect(p.read_text('utf-8-sig')):
                origins.setdefault(ord(c),set()).add(p.relative_to(root).as_posix())
    for line in (root/'l10n/zh.tsv').read_text('utf-8-sig').splitlines():
        if line and not line.startswith('#') and '\t' in line:
            for c in line.split('\t')[1]:
                if ord(c)>=128:
                    origins.setdefault(ord(c),set()).add('l10n/zh.tsv')
    for c in (root/'l10n/cjk_required_extra.txt').read_text('utf8'):
        if ord(c)>=128:
            origins.setdefault(ord(c),set()).add('l10n/cjk_required_extra.txt')
    return origins

def read_atlas(path):
    """Decode the actual lookup index and all bitmap rows, not row comments."""
    src = Path(path).read_text('utf8')
    n = int(re.search(r'#define CJK_GLYPH_COUNT (\d+)',src).group(1))
    mi = re.search(r'static const CjkIndexEntry kCjkIndex\[CJK_GLYPH_COUNT\]\s*=\s*\{([\s\S]+?)\};',src)
    if not mi:
        raise ValueError('missing CJK lookup table')
    index = [(int(cp,16),int(pos)) for cp,pos in re.findall(r'\{\s*(0x[0-9A-Fa-f]+),\s*(\d+)\s*\}',mi.group(1))]
    cps = [cp for cp,pos in index]
    if len(index)!=n or cps!=sorted(set(cps)) or sorted(pos for cp,pos in index)!=list(range(n)):
        raise ValueError('CJK lookup must be unique, sorted and bounded')
    atlas = {cp:{} for cp in cps}
    for scale in SCALES:
        cell = BASE*scale
        mt = re.search(r'kCjkRows%d\[CJK_GLYPH_COUNT \* %d\]\s*=\s*\{([\s\S]+?)\};'%(scale,cell),src)
        if not mt:
            raise ValueError('missing atlas scale %d'%scale)
        vals = [int(s,16) for s in re.findall(r'0x[0-9A-Fa-f]+',re.sub(r'/\*[\s\S]*?\*/','',mt.group(1)))]
        if len(vals)!=n*cell or any(v>>cell for v in vals):
            raise ValueError('CJK bitmap bounds or row count mismatch at scale %d'%scale)
        for cp,pos in index:
            atlas[cp][scale]=vals[pos*cell:(pos+1)*cell]
    return atlas

def verify(root=ROOT,quiet=False):
    origins=required_origins(root)
    atlas=read_atlas(root/'src/cjk_glyphs.c')
    missing=set(origins)-set(atlas)
    empty=[(cp,s) for cp,scales in atlas.items() for s,rows in scales.items()
           if not any(rows) and not chr(cp).isspace()]
    if missing:
        for cp in sorted(missing):
            print('ERROR CJK missing U+%04X (%s): %s'%(cp,chr(cp),', '.join(sorted(origins[cp]))))
    for cp,s in empty:
        print('ERROR CJK empty U+%04X at %dpx'%(cp,BASE*s))
    if not quiet or missing or empty:
        print('CJK coverage: %d/%d authored codepoints; %d size-specific empty glyphs; %d total atlas glyphs'
              %(len(origins)-len(missing),len(origins),len(empty),len(atlas)))
    return not missing and not empty

if __name__=='__main__':
    sys.stdout.reconfigure(encoding='utf8')
    sys.stderr.reconfigure(encoding='utf8')
    raise SystemExit(0 if verify() else 1)
