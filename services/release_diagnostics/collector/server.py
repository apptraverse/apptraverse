"""Test-server control plane: durable telemetry index, releases and rollout policy."""
from __future__ import annotations
import argparse, hashlib, json, mimetypes, os, re, shutil, sqlite3, stat, subprocess
import sys, tempfile, threading, time, uuid, zipfile
from datetime import datetime, timezone
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path, PurePosixPath
from urllib.parse import parse_qs, urlsplit

IDENT = re.compile(r"[a-z][a-z0-9-]{0,47}\Z")
PLATFORM = re.compile(r"[a-z0-9][a-z0-9_-]{0,47}\Z")
EXCLUDED = 'aether'
SDK_REASON = 'SDK telemetry uses a separate collection mechanism; not connected here.'

def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(',', ':'))

def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + '.' + uuid.uuid4().hex + '.tmp')
    try:
        with temporary.open('wb') as f:
            f.write(data); f.flush(); os.fsync(f.fileno())
        os.replace(str(temporary), str(path))
        if os.name != 'nt':
            fd = os.open(str(path.parent), os.O_RDONLY)
            try: os.fsync(fd)
            finally: os.close(fd)
    finally:
        if temporary.exists(): temporary.unlink()

def bucket(application, platform, salt, uid):
    identity = str(uuid.UUID(uid)).lower()
    digest = hashlib.sha256(('\n'.join((application, platform, salt, identity))).encode()).digest()
    return int.from_bytes(digest[:8], 'big') % 10000

@contextmanager
def publisher_guard(directory):
    directory.mkdir(parents=True, exist_ok=True)
    handle=(directory/'publisher.lock').open('a+b')
    locked=False
    try:
        if os.name=='nt':
            import msvcrt
            handle.seek(0);handle.write(b'0');handle.flush();handle.seek(0)
            msvcrt.locking(handle.fileno(),msvcrt.LK_NBLCK,1)
        else:
            import fcntl
            fcntl.flock(handle.fileno(),fcntl.LOCK_EX|fcntl.LOCK_NB)
        locked=True
        yield
    finally:
        if locked:
            if os.name=='nt':
                handle.seek(0);msvcrt.locking(handle.fileno(),msvcrt.LK_UNLCK,1)
            else: fcntl.flock(handle.fileno(),fcntl.LOCK_UN)
        handle.close()

class Conflict(ValueError): pass

class Control:
    def __init__(self, data, store, received, catalogs, inspector, decoder=None):
        self.data, self.store, self.received, self.catalogs = map(Path, (data, store, received, catalogs))
        self.inspector = inspector
        self.lock = threading.RLock()
        self.publish_lock = threading.Lock()
        self.data.mkdir(parents=True, exist_ok=True)
        self.received.mkdir(parents=True, exist_ok=True)
        self.catalogs.mkdir(parents=True, exist_ok=True)
        self.db_path = self.data / 'index.sqlite3'
        if decoder: sys.path.insert(0, str(Path(decoder).resolve()))
        with self.db() as db:
            db.executescript('''
            PRAGMA journal_mode=WAL;
            CREATE TABLE IF NOT EXISTS artifacts (digest TEXT PRIMARY KEY,path TEXT,bytes INTEGER,status TEXT,error TEXT,mtime REAL);
            CREATE TABLE IF NOT EXISTS records (id INTEGER PRIMARY KEY,artifact TEXT,module TEXT,product TEXT,source TEXT,commit_id TEXT,kind TEXT,level TEXT,tag TEXT,time_us INTEGER,received REAL,message TEXT,count INTEGER,samples INTEGER,sum_us INTEGER,min_us INTEGER,max_us INTEGER,detail TEXT);
            CREATE INDEX IF NOT EXISTS records_filter ON records(module,product,kind,id);
            CREATE TABLE IF NOT EXISTS jobs (id TEXT PRIMARY KEY,status TEXT,detail TEXT,created REAL);
            ''')
            db.execute('CREATE TABLE IF NOT EXISTS index_meta (key TEXT PRIMARY KEY,value INTEGER)')
            engine=db.execute("SELECT value FROM index_meta WHERE key='engine'").fetchone()
            if not engine or engine[0]!=3:
                db.execute('DELETE FROM records');db.execute('DELETE FROM artifacts')
                db.execute("INSERT OR REPLACE INTO index_meta VALUES('engine',3)")
            if 'site' not in {r[1] for r in db.execute('PRAGMA table_info(records)')}:
                db.execute("ALTER TABLE records ADD COLUMN site TEXT DEFAULT ''")
            if 'build_id' not in {r[1] for r in db.execute('PRAGMA table_info(records)')}:
                db.execute("ALTER TABLE records ADD COLUMN build_id TEXT DEFAULT ''")
            db.execute('CREATE INDEX IF NOT EXISTS records_deployment ON records(product,source,commit_id,build_id,id)')
            db.execute("UPDATE jobs SET status='failed', detail='Service restarted before publication finished; retry the package upload' WHERE status IN ('queued','validating','publishing')")
    @contextmanager
    def db(self):
        connection = sqlite3.connect(str(self.db_path), timeout=30)
        connection.row_factory = sqlite3.Row
        try:
            with connection:
                yield connection
        finally:
            connection.close()
    def inspect(self, path=None):
        completed = subprocess.run([self.inspector, '--inspect-store', str(path or self.store)], capture_output=True, text=True, timeout=60)
        if completed.returncode: raise ValueError(completed.stderr.strip()[-2000:] or 'Native catalog validation failed')
        return json.loads(completed.stdout)
    def policy(self):
        path = self.data / 'rollouts.tsv'
        if not path.exists(): return dict(generation=0, rules=[])
        line = path.read_text().splitlines()[0]
        if not line.startswith('#aether-rollouts-v1 '): raise ValueError('Unknown rollout policy format')
        return json.loads(line[len('#aether-rollouts-v1 '):])
    def validate_policy(self, body, catalog):
        rules = body.get('rules')
        if not isinstance(rules, list) or len(rules)>1000: raise ValueError('rules must be an array (up to 1000)')
        available = {(r['application'],r['platform'],r['release']) for r in catalog['releases']}
        seen=set(); result=[]
        for rule in rules:
            app, platform, salt = rule['application'], rule['platform'], rule['salt']
            if not IDENT.fullmatch(app) or not PLATFORM.fullmatch(platform): raise ValueError('Invalid application/platform')
            if not isinstance(salt,str) or not re.fullmatch(r'[a-zA-Z0-9_.-]{1,100}',salt): raise ValueError('salt must have 1..100 plain characters')
            key=(app,platform)
            if key in seen: raise ValueError('Duplicate application/platform rule')
            seen.add(key); alloc=rule['allocations']
            if not isinstance(alloc,list) or not 1<=len(alloc)<=20: raise ValueError('Provide 1..20 version allocations')
            total=0; versions=set(); normalized=[]
            for a in alloc:
                release, percent = a['release'], a['percent']
                if type(release) is not int or (app,platform,release) not in available: raise ValueError('Release not published for this platform')
                if release in versions: raise ValueError('Duplicate release')
                if type(percent) not in (int,float) or not 0<=percent<=100: raise ValueError('Invalid percentage')
                basis=round(percent*100)
                if abs(basis-percent*100)>0.00001: raise ValueError('Percentage precision is 0.01')
                versions.add(release);total+=basis;normalized.append(dict(release=release,percent=basis/100))
            if total!=10000: raise ValueError('Percentages must add up to 100')
            result.append(dict(application=app,platform=platform,salt=salt,allocations=normalized))
        return result
    def save_policy(self, body):
        with self.lock:
            old=self.policy()
            if type(body.get('generation')) is not int or body['generation']!=old['generation']: raise Conflict('Policy changed; reload before saving')
            rules=self.validate_policy(body,self.inspect())
            new=dict(generation=old['generation']+1,rules=rules,updatedAt=time.time())
            lines=['#aether-rollouts-v1 '+canonical(new)]
            for r in rules:
                start=0; baseline=r['allocations'][0]['release']
                variants=[a for a in r['allocations'][1:] if a['percent']>0] or [dict(release=baseline,percent=0)]
                for a in variants:
                    end=start+round(a['percent']*100)
                    lines.append('\t'.join(map(str,(r['application'],r['platform'],r['salt'],baseline,a['release'],start,end))))
                    start=end
            history=self.data/'policy-history'
            atomic(history/(str(old['generation'])+'.json'),canonical(old).encode())
            atomic(self.data/'rollouts.tsv', ('\n'.join(lines)+'\n').encode())
            atomic(history/(str(new['generation'])+'.json'),canonical(new).encode())
            return new
    def preview(self, body):
        policy=self.policy()
        for r in policy['rules']:
            if (r['application'],r['platform'])==(body['application'],body['platform']):
                b=bucket(r['application'],r['platform'],r['salt'],body['uid']); end=0; release=r['allocations'][0]['release']
                for a in r['allocations'][1:]:
                    end+=round(a['percent']*100)
                    if b<end: release=a['release'];break
                return dict(release=release,bucket=b,generation=policy['generation'])
        candidates=[r['release'] for r in self.inspect()['releases'] if (r['application'],r['platform'])==(body['application'],body['platform'])]
        if not candidates: raise ValueError('No published platform')
        return dict(release=max(candidates),bucket=None,generation=policy['generation'],policy='latest')
    def rollback(self, body):
        generation=body['targetGeneration']
        if type(generation) is not int or generation<0: raise ValueError('Invalid history generation')
        previous=json.loads((self.data/'policy-history'/(str(generation)+'.json')).read_text())
        return self.save_policy(dict(generation=body['generation'],rules=previous['rules']))
    def scan(self):
        try:
            from telemetry_artifact import decode_artifact
        except ImportError: return
        for path in self.received.rglob('*.aetlog'):
            try:
                if path.stat().st_size>17*1024*1024: raise ValueError('Artifact exceeds protocol limit')
                raw=path.read_bytes(); source=path.parent.name
                digest=hashlib.sha256((source+'\n'+path.stem+'\n'+hashlib.sha256(raw).hexdigest()).encode()).hexdigest()
                with self.db() as db:
                    if db.execute("SELECT 1 FROM artifacts WHERE digest=? AND status='ready'",(digest,)).fetchone(): continue
                report, rows=decode_artifact(raw,self.catalogs)
                source=path.parent.name; received=path.stat().st_mtime
                values=[]
                for row in rows:
                    module=row['space']
                    if module==EXCLUDED: continue
                    metric=row.get('metric',{})
                    message=row.get('message',row.get('description',''))
                    values.append((digest,module,report['product'],source,row['source_commit'],row['kind'],{1:'info',2:'warning',4:'error',8:'debug'}.get(row.get('level'),str(row.get('level','')).lower().lstrip('k')),row.get('tag_name',''),row.get('time_us'),received,message,metric.get('count',0),metric.get('samples',0),metric.get('sum',0),metric.get('min',0),metric.get('max',0),canonical(row),row.get('site_id',''),row.get('build_id','')))
                with self.db() as db:
                    db.execute("DELETE FROM artifacts WHERE path=? AND status='error'",(str(path),))
                    db.execute('DELETE FROM records WHERE artifact=?',(digest,))
                    db.executemany('INSERT INTO records(artifact,module,product,source,commit_id,kind,level,tag,time_us,received,message,count,samples,sum_us,min_us,max_us,detail,site,build_id) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)',values)
                    db.execute('INSERT OR REPLACE INTO artifacts VALUES(?,?,?,?,?,?)',(digest,str(path),len(raw),'ready','',received))
            except Exception as error:
                digest=hashlib.sha256(str(path).encode()).hexdigest()
                with self.db() as db:
                    db.execute('INSERT OR REPLACE INTO artifacts VALUES(?,?,?,?,?,?)',(digest,str(path),0,'error',str(error)[:2000],time.time()))
    def records(self, filters, metrics=False):
        clauses=['kind=?','module<>?']; args=['metric' if metrics else 'log',EXCLUDED]
        for name,column in [('module','module'),('product','product'),('level','level')]:
            if filters.get(name): clauses.append(column+'=?');args.append(filters[name])
        if filters.get('source'):
            source=filters['source']
            try:
                identity=uuid.UUID(source)
                clauses.append('(source=? OR source=?)');args.extend([identity.hex,str(identity)])
            except ValueError:
                clauses.append('source=?');args.append(source)
        if filters.get('search'): clauses.append('(message LIKE ? OR tag LIKE ?)');args.extend(['%'+filters['search']+'%']*2)
        for name,operator in [('since','>='),('until','<=')]:
            if filters.get(name): clauses.append('received'+operator+'?');args.append(float(filters[name]))
        for name,operator in [('from','>='),('to','<=')]:
            if filters.get(name):
                stamp=datetime.fromisoformat(filters[name].replace('Z','+00:00'))
                if stamp.tzinfo is None: stamp=stamp.replace(tzinfo=timezone.utc)
                clauses.append('received'+operator+'?');args.append(stamp.timestamp())
        where=' AND '.join(clauses)
        with self.db() as db:
            if metrics:
                return dict(items=[dict(r) for r in db.execute('SELECT module,product,source AS sourceUid,commit_id AS buildCommit,site AS siteId,tag,SUM(count) AS count,SUM(samples) AS samples,SUM(sum_us) AS sum_us,MIN(CASE WHEN samples>0 THEN min_us END) AS min_us,MAX(max_us) AS max_us FROM records WHERE '+where+' GROUP BY module,product,source,commit_id,site,tag',args)])
            total=db.execute('SELECT COUNT(*) FROM records WHERE '+where,args).fetchone()[0]
            if filters.get('cursor'): where+=' AND id<?';args.append(int(filters['cursor']))
            limit=max(1,min(500,int(filters.get('limit',100))))
            rows=db.execute('SELECT * FROM records WHERE '+where+' ORDER BY id DESC LIMIT ?',args+[limit+1]).fetchall()
            items=[dict(id=r['id'],timestamp=datetime.fromtimestamp(r['received'],timezone.utc).isoformat(),timeUs=r['time_us'],module=r['module'],product=r['product'],sourceUid=r['source'],buildCommit=r['commit_id'],level=r['level'],message=r['message'],tag=r['tag'],detail=json.loads(r['detail'])) for r in rows[:limit]]
            return dict(items=items,total=total,nextCursor=items[-1]['id'] if len(rows)>limit else None,timeBasis='timestamp is keeper receipt time; timeUs is emitter clock')
    def modules(self):
        known={'objects':'Object system','apptraverse':'AppTraverse','product.apptraverse-app':'AppTraverse App','product.aeroadmin-chat':'AeroAdmin Chat'}
        with self.db() as db:
            counts={r['module']:r['n'] for r in db.execute("SELECT module,COUNT(*) n FROM records WHERE kind='log' GROUP BY module")}
        known.update({name:name for name in counts if name!=EXCLUDED and name not in known})
        return dict(items=[dict(id=k,label=v,logs=counts.get(k,0),available=True) for k,v in known.items()],sdkTelemetry=dict(connected=False,reason=SDK_REASON))
    def jobs(self):
        with self.db() as db: return dict(items=[dict(r) for r in db.execute('SELECT * FROM jobs ORDER BY created DESC LIMIT 50')])
    def publish(self, archive, application):
        if not IDENT.fullmatch(application): raise ValueError('Invalid application ID')
        job=uuid.uuid4().hex
        with self.db() as db: db.execute('INSERT INTO jobs VALUES(?,?,?,?)',(job,'queued','',time.time()))
        threading.Thread(target=self.publish_job,args=(job,archive,application),daemon=True).start()
        return dict(id=job,status='queued')
    def publish_job(self, job, archive, application):
        def status(value,detail=''):
            with self.db() as db: db.execute('UPDATE jobs SET status=?,detail=? WHERE id=?',(value,detail,job))
        try:
            with self.publish_lock, tempfile.TemporaryDirectory(prefix='publish-',dir=str(self.data)) as temp:
                status('validating'); stage=Path(temp)
                with zipfile.ZipFile(archive) as z:
                    if len(z.infolist())>50000 or sum(i.file_size for i in z.infolist())>1024*1024*1024: raise ValueError('Package too large')
                    seen=set()
                    for entry in z.infolist():
                        p=PurePosixPath(entry.filename)
                        if p.is_absolute() or '..' in p.parts or '\\' in entry.filename or ':' in entry.filename or stat.S_ISLNK(entry.external_attr>>16): raise ValueError('Unsafe ZIP entry')
                        if entry.filename in seen: raise ValueError('Duplicate ZIP entry')
                        seen.add(entry.filename)
                        if not entry.is_dir():
                            target=stage.joinpath(*p.parts);target.parent.mkdir(parents=True,exist_ok=True)
                            with z.open(entry) as src,target.open('wb') as dst: shutil.copyfileobj(src,dst)
                if not (stage/'catalog.bin').is_file(): raise ValueError('ZIP root must contain catalog.bin and its component files')
                # Archive exact maps with a release, before new clients can emit
                # records. A missing map never falls back to another build.
                maps=[]
                for mapping in (stage/'telemetry-catalogs').rglob('*'):
                    if mapping.is_dir(): continue
                    if mapping.parent!=stage/'telemetry-catalogs' or not re.fullmatch(r'[0-9a-f]{64}\.json',mapping.name): raise ValueError('Invalid telemetry catalog path')
                    if mapping.stat().st_size>4*1024*1024: raise ValueError('Telemetry catalog exceeds 4 MiB')
                    raw=mapping.read_bytes()
                    if hashlib.sha256(raw).hexdigest()!=mapping.stem: raise ValueError('Telemetry catalog hash mismatch')
                    metadata=json.loads(raw)
                    if not isinstance(metadata,dict) or not isinstance(metadata.get('space'),str) or not isinstance(metadata.get('tags'),list) or not isinstance(metadata.get('source_revision'),dict): raise ValueError('Invalid telemetry catalog metadata')
                    target=self.catalogs/mapping.name
                    if target.exists() and target.read_bytes()!=raw: raise ValueError('Archived telemetry catalog is corrupt')
                    maps.append((target,raw))
                incoming=self.inspect(stage)
                if not incoming.get('releases'): raise ValueError('Empty release catalog')
                destination=self.store/'apps'/('app-'+application)
                with publisher_guard(destination):
                    if (destination/'catalog.bin').is_file():
                        old=self.inspect(destination)
                        old_versions={canonical({k:v for k,v in r.items() if k!='application'}) for r in old['releases']}
                        new_versions={canonical({k:v for k,v in r.items() if k!='application'}) for r in incoming['releases']}
                        if not old_versions.issubset(new_versions): raise ValueError('Publication must preserve previous releases and executable revisions')
                        old_components={canonical({k:v for k,v in r.items() if k!='application'}) for r in old.get('components',[])}
                        new_components={canonical({k:v for k,v in r.items() if k!='application'}) for r in incoming.get('components',[])}
                        if not old_components.issubset(new_components): raise ValueError('Publication must preserve immutable component IDs, paths and sizes')
                    # Preflight every immutable file before making any version visible.
                    for f in stage.rglob('*'):
                        if f.is_file() and f.name not in ('catalog.bin','publisher.lock'):
                            dst=destination/f.relative_to(stage)
                            if dst.exists() and hashlib.sha256(dst.read_bytes()).digest()!=hashlib.sha256(f.read_bytes()).digest(): raise ValueError('Immutable file differs: '+str(f.relative_to(stage)))
                    status('publishing');destination.mkdir(parents=True,exist_ok=True)
                    for f in stage.rglob('*'):
                        if f.is_file() and f.name not in ('catalog.bin','publisher.lock'):
                            dst=destination/f.relative_to(stage)
                            if not dst.exists(): atomic(dst,f.read_bytes())
                    for target,raw in maps:
                        if not target.exists(): atomic(target,raw)
                    # Same lock as rollout writes: release list and policy cannot race.
                    with self.lock: atomic(destination/'catalog.bin',(stage/'catalog.bin').read_bytes())
                status('published',canonical(dict(application=application,releases=incoming['releases'])))
        except Exception as error: status('failed',str(error)[:2000])
        finally:
            try: Path(archive).unlink()
            except OSError: pass

class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args): pass
    def reply(self, status, body):
        data=canonical(body).encode();self.send_response(status)
        self.send_header('Content-Type','application/json; charset=utf-8');self.send_header('Content-Length',str(len(data)))
        self.send_header('Cache-Control','no-store');self.end_headers();self.wfile.write(data)
    def body(self, limit=1024*1024):
        length=int(self.headers.get('Content-Length','0'))
        if not 0<=length<=limit: raise ValueError('Request too large')
        raw=self.rfile.read(length)
        if len(raw)!=length: raise ValueError('Incomplete body')
        return json.loads(raw or b'{}')
    def do_GET(self): self.handle_request('GET')
    def do_POST(self): self.handle_request('POST')
    def do_PUT(self): self.handle_request('PUT')
    def handle_request(self, method):
        try:
            parsed=urlsplit(self.path);path=parsed.path
            if path.startswith('/services/'): path=path[len('/services'):]
            query={k:v[-1] for k,v in parse_qs(parsed.query).items()}; c=self.server.control
            if method=='GET':
                if path=='/api/status':
                    configuration=c.data/'services.json'
                    value=json.loads(configuration.read_text()) if configuration.exists() else dict(services=[])
                    for service in value.get('services',[]):
                        if service.get('unit'):
                            try:
                                state=subprocess.run(['systemctl','is-active',service['unit']],capture_output=True,text=True,timeout=3).stdout.strip()
                                service['status']='running' if state=='active' else (state or 'unknown')
                            except (OSError,subprocess.TimeoutExpired): service['status']='unknown'
                    value.update(sdkTelemetry=dict(connected=False,reason=SDK_REASON),time=time.time(),noAuthentication=True)
                    with c.db() as db: value['artifacts']=[dict(r) for r in db.execute('SELECT path,bytes,status,error,mtime FROM artifacts ORDER BY mtime DESC LIMIT 20')]
                    return self.reply(200,value)
                if path=='/api/telemetry/modules': return self.reply(200,c.modules())
                if path=='/api/telemetry/logs': return self.reply(200,c.records(query))
                if path=='/api/telemetry/metrics': return self.reply(200,c.records(query,True))
                if path=='/api/releases': return self.reply(200,c.inspect())
                if path=='/api/rollouts':
                    result=c.policy();result['history']=[int(p.stem) for p in (c.data/'policy-history').glob('*.json')]
                    return self.reply(200,result)
                if path=='/api/jobs': return self.reply(200,c.jobs())
                if path.startswith('/api/'): return self.reply(404,dict(error='Not found'))
                static=self.server.web
                file=(static/('index.html' if path in ('/','/index.html') else path.lstrip('/'))).resolve()
                if static not in file.parents or not file.is_file(): return self.reply(404,dict(error='Not found'))
                data=file.read_bytes();self.send_response(200);self.send_header('Content-Type',mimetypes.guess_type(str(file))[0] or 'application/octet-stream');self.send_header('Content-Length',str(len(data)));self.send_header('Cache-Control','no-cache');self.end_headers();self.wfile.write(data);return
            if path=='/api/releases' and method=='POST':
                length=int(self.headers.get('Content-Length','0'))
                if not 0<length<=512*1024*1024: raise ValueError('ZIP size must be 1..512 MiB')
                fd,name=tempfile.mkstemp(prefix='upload-',suffix='.zip',dir=str(c.data));remaining=length
                try:
                    with os.fdopen(fd,'wb') as output:
                        while remaining:
                            chunk=self.rfile.read(min(1024*1024,remaining))
                            if not chunk: raise ValueError('Incomplete upload')
                            output.write(chunk);remaining-=len(chunk)
                    return self.reply(202,c.publish(Path(name),query.get('application','')))
                except Exception:
                    Path(name).unlink();raise
            body=self.body()
            if path=='/api/rollouts' and method=='PUT': return self.reply(200,c.save_policy(body))
            if path=='/api/rollouts/preview' and method=='POST': return self.reply(200,c.preview(body))
            if path=='/api/rollouts/rollback' and method=='POST': return self.reply(200,c.rollback(body))
            return self.reply(404,dict(error='Not found'))
        except Conflict as error: self.reply(409,dict(error=str(error)))
        except (ValueError,KeyError,FileNotFoundError,zipfile.BadZipFile) as error: self.reply(400,dict(error=str(error)))
        except Exception as error: self.reply(500,dict(error=str(error)))

def main():
    p=argparse.ArgumentParser()
    for name in ('data','store','received','catalogs','decoder','native-inspector','web'): p.add_argument('--'+name,required=True)
    p.add_argument('--host',default='127.0.0.1');p.add_argument('--port',type=int,default=8765)
    args=p.parse_args(); control=Control(args.data,args.store,args.received,args.catalogs,args.native_inspector,args.decoder)
    def index_loop():
        while True:
            try: control.scan()
            except Exception as error: print('Telemetry index:',error,flush=True)
            time.sleep(3)
    threading.Thread(target=index_loop,daemon=True).start()
    server=ThreadingHTTPServer((args.host,args.port),Handler);server.control=control;server.web=Path(args.web).resolve()
    print('Aether services control listening on',args.host,args.port,flush=True);server.serve_forever()
if __name__=='__main__': main()
