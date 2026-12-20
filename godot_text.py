"""Godot text scenes and unencrypted standalone Godot 4 PCK containers."""
import csv
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct

MAX = 16*1024**2
TEXT = re.compile(r'(?m)^([ \t]*(?:text|placeholder_text|tooltip_text|title|dialog_text|button_text|dialogue)[ \t]*=[ \t]*)("(?:[^"\\\r\n]|\\.)*")([ \t]*\r?)$')


def sources(root,exe):
    primary=root/((Path(exe).stem if exe else '')+'.pck')
    if primary.is_file() and not primary.is_symlink():
        return [primary]
    if not (root/'project.godot').is_file():
        return []
    return sorted(p for p in root.rglob('*') if p.is_file() and not p.is_symlink()
                  and p.suffix.lower() in ('.tscn','.tres','.csv')
                  and not {'.godot','addons','.git'} & set(p.relative_to(root).parts))


def edit(raw,name,src,dst,emit,flush):
    if len(raw)>MAX:
        return raw
    encoding='utf-8-sig' if raw.startswith(b'\xef\xbb\xbf') else 'utf-8'
    text=raw.decode(encoding)
    if name.lower().endswith('.csv'):
        rows=list(csv.reader(io.StringIO(text,newline=''),strict=True))
        if not rows or rows[0].count(src)!=1 or rows[0].count(dst)!=1:
            return raw
        a,b=rows[0].index(src),rows[0].index(dst)
        changed=False
        for row in rows[1:]:
            if len(row)==len(rows[0]) and row[a].strip() and not row[b].strip():
                row[b]=row[a]
                emit(name,row,b,'',row[0])
                changed=True
        if not changed:
            return raw
        flush()
        out=io.StringIO(newline='')
        csv.writer(out,lineterminator='\r\n' if '\r\n' in text else '\n').writerows(rows)
        return out.getvalue().encode(encoding)
    if not text.lstrip().startswith(('[gd_scene ', '[gd_resource ')):
        return raw
    values={}
    for m in TEXT.finditer(text):
        try:
            value=json.loads(m[2])
        except ValueError:
            continue
        if any(c.isalpha() for c in value) and not value.startswith(('res://','user://')):
            key=m.start()
            values[key]=value
            emit(name,values,key)
    flush()
    def replace(m):
        if m.start() not in values:
            return m[0]
        return m[1]+json.dumps(values[m.start()],ensure_ascii=False)+m[3]
    return TEXT.sub(replace,text).encode(encoding)


def index(f):
    size=os.fstat(f.fileno()).st_size
    def read(fmt):
        data=f.read(struct.calcsize(fmt))
        if len(data)!=struct.calcsize(fmt):
            raise ValueError('Godot • truncated directory')
        return struct.unpack(fmt,data)
    f.seek(0)
    magic,version,major,_,_,flags,base=read('<4sIIIIIQ')
    if magic!=b'GDPC' or version not in (2,3,4) or major!=4 or flags & ~2 or base>size:
        raise ValueError('Godot • unsupported pack')
    offset=96 if version==2 else read('<Q')[0]
    f.seek(offset)
    count,=read('<I')
    if count>150000:
        raise ValueError('Godot • too many files')
    names=set()
    entries=[]
    for _ in range(count):
        n,=read('<I')
        if not 0<n<=4096:
            raise ValueError('Godot • name length')
        name=f.read(n).rstrip(b'\0').decode('utf-8').removeprefix('res://')
        if not name or name in names or '\0' in name or '..' in Path(name).parts or Path(name).is_absolute():
            raise ValueError('Godot • invalid path')
        names.add(name)
        entry=f.tell()
        start,length,checksum,kind=read('<QQ16sI')
        if base+start+length>size:
            raise ValueError('Godot • file bounds')
        if kind==0 and length<=MAX and name.lower().endswith(('.tscn','.tres','.csv')):
            entries.append((name,entry,base+start,length,checksum))
    return base,entries


def translate(path,src,dst,emit,flush):
    if path.suffix.lower()!='.pck':
        if path.stat().st_size<=MAX:
            raw=path.read_bytes()
            result=edit(raw,path.name,src,dst,emit,flush)
            if raw!=result:
                path.write_bytes(result)
        return
    # Append only changed resources and update their existing directory entries.
    # Original packed members remain intact; never extract archive paths to the host.
    with path.open('r+b') as f:
        base,items=index(f)
        updated={}
        for name,entry,pos,length,check in items:
            f.seek(pos)
            raw=f.read(length)
            if check!=bytes(16) and hashlib.md5(raw,usedforsecurity=False).digest()!=check:
                raise ValueError('Godot • checksum mismatch')
            translated=edit(raw,name,src,dst,emit,flush)
            if raw==translated:
                continue
            f.seek(0,2)
            f.write(bytes(-f.tell()%32))
            start=f.tell()
            f.write(translated)
            digest=hashlib.md5(translated,usedforsecurity=False).digest()
            f.seek(entry)
            f.write(struct.pack('<QQ16s',start-base,len(translated),digest))
            updated[name]=digest
        f.flush()
        for name,_,pos,length,digest in index(f)[1]:
            if name in updated:
                f.seek(pos)
                if digest!=updated.pop(name) or hashlib.md5(f.read(length),usedforsecurity=False).digest()!=digest:
                    raise ValueError('Godot • validation failed')
        if updated:
            raise ValueError('Godot • missing resource')
