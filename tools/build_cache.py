"""Content identities for incremental compilation; no compiler is invoked here."""
import hashlib
import json
from pathlib import Path
import tempfile


def file_digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def inputs_digest(root, paths):
    root = Path(root)
    digest = hashlib.sha256()
    for path in sorted(set(Path(p) for p in paths)):
        relative = path.relative_to(root).as_posix().encode('utf-8')
        digest.update(relative + b'\0')
        digest.update(file_digest(path).encode('ascii') + b'\0')
    return digest.hexdigest()


def include_digest(root):
    root = Path(root)
    paths = list((root / 'include').rglob('*.h'))
    paths += list((root / 'include').rglob('*.inc'))
    # Several domains keep private declarations beside their C consumers.
    paths += list((root / 'src').rglob('*.h'))
    paths += list((root / 'src').rglob('*.inc'))
    paths += list((root / 'third_party').rglob('*.h'))
    return inputs_digest(root, paths)


def native_resource_digest(root, embed_music=False):
    """Track exactly the resource files passed to the native build inputs."""
    root = Path(root)
    paths = [p for p in (root / 'res').rglob('*')
             if p.is_file() and p.suffix.lower() in {'.rc', '.h', '.ico', '.manifest', '.bmp', '.png', '.c3v', '.c3p'}]
    if embed_music:
        paths.extend((root / 'music').glob('*.mp3'))
    return inputs_digest(root, paths)


def tool_identity(path):
    path = Path(path).resolve()
    stat = path.stat()
    return dict(path=str(path), size=stat.st_size, modified_ns=stat.st_mtime_ns)


def read_profile(path):
    try:
        value = json.loads(Path(path).read_text(encoding='utf-8'))
        return value if isinstance(value, dict) else {}
    except (OSError, ValueError):
        return {}


def write_profile(path, profile):
    """Publish compilation metadata only after successful linking, atomically."""
    path = Path(path)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8', dir=path.parent,
                                         prefix='compile-', suffix='.tmp', delete=False) as stream:
            temporary = Path(stream.name)
            json.dump(profile, stream, sort_keys=True, indent=2)
            stream.write('\n')
        temporary.replace(path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


VALIDATION_DIRECTORIES = ('src', 'include', 'tests', 'tools', 'l10n', 'third_party',
                          '.github', 'web', 'res', 'music')
VALIDATION_SUFFIXES = {'.c', '.h', '.inc', '.py', '.json', '.tsv', '.yml', '.yaml',
                       '.cmd', '.sav', '.html', '.js', '.rc', '.ico', '.manifest', '.mp3'}


def is_validation_input(relative):
    path = Path(relative)
    return (bool(path.parts) and path.parts[0] in VALIDATION_DIRECTORIES and
            not {'__pycache__', 'dist'}.intersection(path.parts) and
            path.suffix.lower() in VALIDATION_SUFFIXES)


def validation_input_paths(root):
    root = Path(root)
    return [path for directory in VALIDATION_DIRECTORIES for path in (root/directory).rglob('*')
            if path.is_file() and is_validation_input(path.relative_to(root))]


def validation_digest(root):
    """Bind evidence to code, tests, validation tools and workflows, not build outputs."""
    return inputs_digest(root, validation_input_paths(root))
