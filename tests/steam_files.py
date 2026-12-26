"""Writes the binary files the Steam client keeps, for a pretend Steam folder."""
import struct


def tree(value, keys=None):
    out = b''
    for name, item in value.items():
        if keys is None:
            head = name.encode()+b'\0'
        else:
            if name not in keys:
                keys.append(name)
            head = struct.pack('<I', keys.index(name))
        if isinstance(item, dict):
            out += b'\0'+head+tree(item, keys)
        elif isinstance(item, int):
            out += b'\2'+head+struct.pack('<I', item)
        else:
            out += b'\1'+head+item.encode()+b'\0'
    return out+b'\x08'


def shortcuts(rows):
    return tree({'shortcuts': {str(i): row for i, row in enumerate(rows)}})


def info(name, *launch):
    """launch: (file, systems, arguments)"""
    return dict(common=dict(name=name), config=dict(launch={
        str(i): dict(executable=file, arguments=args, config=dict(oslist=system)) for i, (file, system, args) in enumerate(launch)}))


def table(keys):
    return b''.join(k.encode()+b'\0' for k in keys)


def appinfo_file(apps, version):
    """One file for every game: format 40 (names in place) or 41 (names in a table at the end)."""
    keys, body = ([] if version == 41 else None), b''
    for app, value in apps.items():
        data = bytes(60)+tree(dict(appinfo=value), keys)+b'\x08'
        body += struct.pack('<II', app, len(data))+data
    body += bytes(4)
    head = struct.pack('<II', 0x07564400 | version, 1)
    if keys is None:
        return head+body
    return head+struct.pack('<Q', 16+len(body))+body+struct.pack('<I', len(keys))+table(keys)


def appinfo_shard(apps, bucket=0):
    """The format of current clients: 256 files with an index."""
    keys, records, index = [], b'', b''
    for app, value in apps.items():
        data = bytes(20)+tree(dict(appinfo=value), keys)
        index += struct.pack('<3I', app, len(records), len(data)).ljust(80, b'\0')
        records += data
    names = table(keys)
    return struct.pack('<9I', 0x0756442A, 1, bucket, 256, len(apps), len(index), len(keys), len(names), len(records))+bytes(8)+index+names+records
