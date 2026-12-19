"""Edit known dialogue fields on staging copies only. UnityPy never loads the game process."""
import hashlib
import re
import struct

FIELDS = {
    'DialogueNode': ('text', 'editedText'),
    'TextingNode': ('messageText', 'messageTextHighCorruptionVariant',
                    'messageTextHighRelationshipVariant', 'protagonistComment'),
    'Dialogue': ('Text', 'text', 'dialogueText'),
    'DialogueChoice': ('Text',),
    'UILocalization': ('_originalText',),
    'TextMeshProUGUI': ('m_text',), 'TextMeshPro': ('m_text',), 'Text': ('m_Text',),
}
MAX_FILE = 512 * 1024**2


def containers(folder):
    for data in folder.iterdir():
        if not (data.name.lower().endswith('_data') and data.is_dir()):
            continue
        for p in sorted(data.rglob('*')):
            if p.name == 'globalgamemanagers.assets' or not p.is_file():
                continue
            if p.suffix.lower() in {'.assets', '.bundle'} or re.fullmatch(r'level\d+', p.name):
                if 20 <= p.stat().st_size <= MAX_FILE:
                    yield p


def schemas(folder):
    import UnityPy
    from UnityPy.helpers.TypeTreeGenerator import TypeTreeGenerator
    dirs = [d for d in folder.iterdir() if d.is_dir() and d.name.endswith('_Data')]
    if len(dirs) != 1:
        return {}
    data = dirs[0]
    meta = data / 'globalgamemanagers.assets'
    if not meta.is_file() or meta.stat().st_size > MAX_FILE:
        return {}
    env = UnityPy.load(meta.read_bytes())
    classes = {}
    for obj in env.objects:
        if obj.type.name != 'MonoScript':
            continue
        script = obj.read()
        if script.m_ClassName in FIELDS:
            classes[obj.path_id] = script
    if not classes:
        return {}
    # AssetStudio parses IL2CPP metadata or managed assemblies as data.
    gen = TypeTreeGenerator(env.file.unity_version, 'AssetStudio')
    gen.load_local_game(str(folder))
    result = {}
    for oid, script in classes.items():
        full = '.'.join(filter(None, (script.m_Namespace, script.m_ClassName)))
        try:
            result[oid] = (script.m_ClassName, gen.get_nodes_up(script.m_AssemblyName, full))
        except (ValueError, AssertionError, RuntimeError):
            continue
    return result


def readable(s):
    return (isinstance(s, str) and 1 < len(s.strip()) <= 1800 and any(c.isalpha() for c in s)
            and not any(c in s for c in ('\x00', '://', '\\', '::', '_', '[[', ']]'))
            and not re.fullmatch(r'[\da-fA-F-]{12,}', s)
            and not re.search(r'[^\s]+\.(?:png|jpg|txt|xml|wav|mp3|json|csv)$', s, re.I))


def slots(cls, data):
    for key in FIELDS.get(cls, ()):
        if readable(data.get(key)):
            yield data, key
    if cls == 'Dialogue':
        for line in data.get('Lines') or ():
            if isinstance(line, dict) and readable(line.get('Text')):
                yield line, 'Text'


def signature(obj):
    owner = obj.assets_file
    return ('' if owner.parent is owner.environment else owner.name), obj.path_id, obj.type.name


def serialize(obj, data, tree):
    from UnityPy.helpers import TypeTreeHelper
    from UnityPy.streams import EndianBinaryWriter
    writer = EndianBinaryWriter(endian=obj.reader.endian)
    TypeTreeHelper.write_typetree(data, tree, writer, obj.assets_file)
    return writer.bytes


def parse(obj, trees):
    if obj.type.name != 'MonoBehaviour' or obj.byte_size < 32 or obj.byte_size > 8*1024**2:
        return
    raw = obj.get_raw_data()
    ext, script = struct.unpack_from('<iq', raw, 16)
    refs = obj.assets_file.externals
    if not (0 < ext <= len(refs) and refs[ext-1].name == 'globalgamemanagers.assets' and script in trees):
        return
    cls, tree = trees[script]
    try:
        data = obj.read_typetree(tree)
        if serialize(obj, data, tree) != raw:
            return
    except (ValueError, KeyError, IndexError, TypeError, EOFError, struct.error):
        return
    return cls, tree, data


def rewrite(path, trees, emit, flush):
    import UnityPy
    from UnityPy.files import BundleFile, SerializedFile
    try:
        env = UnityPy.load(path.read_bytes())
    except (ValueError, EOFError, TypeError, struct.error):
        return
    if not isinstance(env.file, (SerializedFile, BundleFile)):
        return
    pending = []
    changed = {}

    def commit_batch():
        flush()
        for obj, tree, data in pending:
            encoded = serialize(obj, data, tree)
            if encoded != obj.get_raw_data():
                obj.set_raw_data(encoded)
                changed[signature(obj)] = tree
        pending.clear()

    for obj in env.objects:
        info = parse(obj, trees)
        if not info:
            continue
        cls, tree, data = info
        fields = list(slots(cls, data))
        if not fields:
            continue
        pending.append((obj, tree, data))
        for row, key in fields:
            emit('Unity', row, key)
        if len(pending) >= 48:
            commit_batch()
    commit_batch()
    if not changed:
        return
    expected = {signature(o): hashlib.sha256(o.data if o.data is not None else o.get_raw_data()).digest()
                for o in env.objects}
    payload = env.file.save(packer='original') if isinstance(env.file, BundleFile) else env.file.save()
    del env
    reread = UnityPy.load(payload)
    for obj in reread.objects:
        key = signature(obj)
        if expected.pop(key, None) != hashlib.sha256(obj.get_raw_data()).digest():
            raise ValueError('Unity • asset verification failed')
        if key in changed:
            obj.read_typetree(changed[key])
    if expected:
        raise ValueError('Unity • missing objects')
    path.write_bytes(payload)
