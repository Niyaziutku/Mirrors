"""Private resumable translation memory and per-copy restoration records."""
from pathlib import Path
import hashlib
import json
import os
import re
import shutil
import sqlite3
import tempfile


def direct(path):
    if path.is_symlink() or path.resolve() != path:
        raise ValueError('Unsafe translation path')
    return path


def digest(p):
    if not p.exists():
        return None
    if not direct(p).is_file() or p.stat().st_nlink != 1:
        raise ValueError('Unexpected file')
    with p.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()


def write_json(p,data):
    with tempfile.NamedTemporaryFile(dir=p.parent,mode='w',delete=False) as f:
        json.dump(data,f)
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name,p)


class Memory:
    def __init__(self, job, pair, mode, provider='offline'):
        self.path=direct(job)
        self.path.mkdir(parents=True,exist_ok=True,mode=0o700)
        previous=direct(job/'job.json')
        self.legacy=False
        if previous.exists():
            saved=json.loads(previous.read_text())
            self.legacy='provider' not in saved or saved.get('legacy',False)
        self.scope=[pair,mode]
        if provider!='offline':
            self.scope.append(provider)
        self.saved=0
        db=direct(job/'lines.sqlite')
        if db.exists() and db.stat().st_nlink != 1:
            raise ValueError('Invalid cache')
        self.db=sqlite3.connect(db)
        self.db.execute('PRAGMA trusted_schema=OFF')
        self.db.execute('CREATE TABLE IF NOT EXISTS lines (key TEXT PRIMARY KEY, value TEXT NOT NULL)')
        write_json(job/'job.json',dict(pair=pair,mode=mode,provider=provider,legacy=self.legacy))

    def lookup(self,key,compute):
        k=hashlib.sha256(json.dumps([self.scope,key],ensure_ascii=False).encode()).hexdigest()
        row=self.db.execute('SELECT value FROM lines WHERE key=?',(k,)).fetchone()
        if row:
            self.saved+=1
            return row[0]
        result=compute()
        self.db.execute('INSERT INTO lines VALUES(?,?)',(k,result))
        return result

    def commit(self):
        self.db.commit()

    def finish(self):
        self.db.close()
        for name in ('lines.sqlite','lines.sqlite-journal','job.json'):
            (self.path/name).unlink(missing_ok=True)
        try:
            self.path.rmdir()
        except OSError:
            pass


def backup(source, copy, dest, records, clone):
    """Capture originals for changed paths only. Keep data outside the runnable copy."""
    direct(records).mkdir(parents=True,exist_ok=True,mode=0o700)
    target=direct(records/dest.name)
    changes=[]
    with tempfile.TemporaryDirectory(dir=records) as tmp:
        staging=Path(tmp)/'changes'
        staging.mkdir()
        names={p.relative_to(root) for root in (source,copy) for p in root.rglob('*') if p.is_file()}
        for name in sorted(names):
            before,after=direct(source/name),direct(copy/name)
            if before.exists() and after.exists():
                a,b=before.stat(),after.stat()
                if (a.st_size,a.st_mtime_ns)==(b.st_size,b.st_mtime_ns):
                    continue
            old,new=digest(before),digest(after)
            if old==new:
                continue
            if old:
                clone(before,staging/str(len(changes)))
            changes.append(dict(path=str(name),original=old,translated=new))
        write_json(staging/'manifest.json',dict(version=1,source=str(source),output=str(dest),files=changes))
        staging.rename(target)
    return target


def restore(root, name):
    if not re.fullmatch(r'translation-[0-9a-f]{14}',name):
        raise ValueError('Invalid copy')
    dest=direct(root/'games'/name)
    record=direct(root/'state/diyalog/undo'/name)
    manifest=direct(record/'manifest.json')
    data=json.loads(manifest.read_text())
    if data.get('version')!=1 or data['output']!=str(dest) or not dest.is_dir():
        raise ValueError('Invalid record')
    pending=[]
    for index,change in enumerate(data['files']):
        rel=Path(change['path'])
        if rel.is_absolute() or '..' in rel.parts or not rel.parts:
            raise ValueError('Invalid file')
        p=direct(dest/rel)
        old,new=change['original'],change['translated']
        current=digest(p)
        if current==old:
            continue
        if current!=new:
            raise ValueError('Copy modified after translation')
        original=direct(record/str(index))
        if old and digest(original)!=old:
            raise ValueError('Backup changed')
        pending.append((p,original,old,new))
    # Preflight all entries before the first write. Re-running after interruption is idempotent.
    for path,original,old,new in pending:
        if digest(direct(path))!=new:
            raise ValueError('Copy changed')
        if not old:
            path.unlink()
        else:
            with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
                temp=Path(tmp)/'restore'
                shutil.copy2(original,temp)
                os.replace(temp,path)
    shutil.rmtree(record)
    return len(pending)


def load_phrases(state, identity, pair):
    path = direct(state/'phrases'/(identity+'-'+pair+'.txt'))
    if not path.exists():
        return {}
    if not path.is_file() or path.stat().st_size>65536 or path.stat().st_nlink!=1:
        raise ValueError('Invalid phrase list')
    entries={}
    for row in path.read_text(encoding='utf-8').splitlines():
        if not row.strip():
            continue
        key,separator,value = row.partition('=')
        key,value=key.strip(),value.strip()
        if (not separator or not key or not value or key in entries or
                re.search(r'[\x00-\x1f\x7f{}<>\[\]\\%$]',row)):
            raise ValueError('Invalid phrase list')
        entries[key]=value
    return entries
