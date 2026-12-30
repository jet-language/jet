# judge.py ROOT OUT [SHARD OF]: the core must refuse every body the old checker finds an error in.
#   ROOT is a folder, or a text file that names .jet files. The core goes first (thousands of files in seconds); the old checker is asked
#   only about files where a body was taken, since a refused body can't be a hole. ALL=1 asks about every file, to learn which codes they give.
#   Old verdicts are kept in OUT/old.jsonl by file content and compiler, so a rerun after a commit asks only the core.
#   A run asks for SECONDS (default 50) at most and says how many files are left; the next run goes on there. Files come in ROOT's order.
#   CMD='lint' asks `jet lint`, which gives messages `jet check` keeps quiet about.
#   env: JET (old compiler), RUN (the core's bench), JOBS (default 2). Writes OUT/holes.txt, OUT/later.txt (another stage's messages, Refused/elsewhere.tsv), OUT/missed.txt (warnings), OUT/codes.tsv
import sys,os,re,time,json,hashlib,subprocess,collections
from concurrent.futures import ThreadPoolExecutor
root,out=map(os.path.abspath,sys.argv[1:3]);shard,of=map(int,sys.argv[3:5] or (0,1))
JET,RUN=os.environ['JET'],os.environ['RUN'];JOBS=int(os.environ.get('JOBS','2'));CMD=os.environ.get('CMD','check --keep-going').split();os.makedirs(out,exist_ok=True)
stamp=str(os.stat(JET).st_size)+('' if CMD[0]=='check' and len(CMD)==2 else ' '.join(CMD));db={};store=f'{out}/old.{shard}.jsonl' if of>1 else f'{out}/old.jsonl'
for f in os.listdir(out):
    if f.startswith('old.') and f.endswith('.jsonl'):
        for l in open(f'{out}/{f}'):
            if l.endswith('}\n'):r=json.loads(l);db[r['key']]=r
files=[]
if os.path.isfile(root):files=[os.path.join(os.path.dirname(root),l.strip()) for l in open(root)];root=os.path.dirname(root)
else:
  for d,ds,fs in os.walk(root):
      ds[:]=sorted(x for x in ds if x!='.jet')
      files+=[os.path.join(d,f) for f in sorted(fs) if f.endswith('.jet') and f!='package.jet' and ' ' not in d+f and os.path.isfile(os.path.join(d,f))]
WIDE=re.compile(rb'Close|core\.mem|impl ')
def key(p):return hashlib.sha256((stamp+p[len(root):]).encode()+open(p,'rb').read()).hexdigest()
keys={p:key(p) for p in files};files=[p for p in files if int(keys[p][:8],16)%of==shard]
stop=time.time()+float(os.environ.get('SECONDS_MAX','50'))
def old(p):
    if time.time()>stop:return None
    try:r=subprocess.run([JET,CMD[0],'--json',*CMD[1:],*(['--threads','1'] if CMD[0]=='check' else []),os.path.basename(p)],cwd=os.path.dirname(p),capture_output=True,timeout=15)
    except subprocess.TimeoutExpired:return {'key':keys[p],'file':p[len(root)+1:],'bad':'timeout','rows':[]}
    rows=[];bad=''
    try:
        for x in (json.loads(r.stdout)['reports'] if CMD[0]=='check' else [y for y in map(json.loads,r.stdout.splitlines()) if 'code' in y]):
            s=x.get('span') or {}
            rows.append([x['severity'],x['code'],s.get('file') or '',s.get('start',-1),x['message'][:120]])
    except Exception:bad=f'no report, rc {r.returncode} '+(r.stdout+r.stderr).decode(errors='replace')[:160]
    return {'key':keys[p],'file':p[len(root)+1:],'bad':bad,'rows':rows}
# the core: 250 files a run, each a package of its own; a run that stops is halved until the file is alone
def core(ps):
    l=f'{out}/list.{keys[ps[0]][:12]}.{len(ps)}';open(l,'w').write(''.join(f'{p} t{keys[p][:12]} main\n' for p in ps if ' ' not in p))
    try:r=subprocess.run([RUN,l,'1','refused'],capture_output=True,text=True,timeout=60);ok=r.returncode==0
    except subprocess.TimeoutExpired:ok=False
    os.remove(l)
    if not ok:
        if len(ps)>1:h=len(ps)//2;return core(ps[:h])+core(ps[h:])
        return [('died',0,ps[0],0,0,'')]
    return [(w[0],int(w[1]),w[2],int(w[3]),int(w[4]),w[5]) for w in map(str.split,r.stdout.splitlines()) if len(w)==6 and w[0] in('taken','refused') and w[2][0]=='/']
shared=[p for p in files if not WIDE.search(open(p,'rb').read())];inside=set(shared)   # one that sets a switch of the whole program (tests.py, WIDE) runs alone
bodies=collections.defaultdict(list);died=[]
with ThreadPoolExecutor(JOBS) as t:
    for rs in t.map(core,[shared[i:i+250] for i in range(0,len(shared),250)]+[[p] for p in files if p not in inside]):
        for r in rs:
            if r[0]=='died':died.append(r[2])
            else:bodies[r[2]].append(r)
asked=[p for p in files if os.environ.get('ALL') or any(b[0]=='taken' for b in bodies[p])]
todo=[p for p in asked if keys[p] not in db]
with ThreadPoolExecutor(JOBS) as t,open(store,'a') as o:
    for r in t.map(old,todo):
        if r:db[r['key']]=r;o.write(json.dumps(r)+'\n');o.flush()
left=[p for p in asked if keys[p] not in db];asked=[p for p in asked if keys[p] in db]
away=[w.rstrip('\n').split('\t') for w in open(os.path.dirname(os.path.abspath(__file__))+'/Cases.fixture/Refused/elsewhere.tsv') if w[0]!='#']
holes=[];later=[];missed=[];codes={};n=collections.Counter()
for p in asked:
    r=db[keys[p]];n['no old verdict' if r['bad'] else 'judged']+=1
    for sev,code,f,at,msg in r['rows']:
        if os.path.basename(f)!=os.path.basename(p):n['report in another file']+=1;continue
        hit=[b for b in bodies[p] if b[3]<=at<b[4]]
        if sev=='error':
            place='body' if hit else 'declaration';size=os.path.getsize(p);c=codes.setdefault(code,{})
            if place not in c or size<c[place][0]:c[place]=(size,p[len(root)+1:],len({x[1] for x in r['rows'] if x[0]=='error'}))
        n[f'{sev} in '+(hit[0][0] if hit else 'no body')]+=1
        if hit and any(b[0]=='taken' for b in hit):(later if any(code==c and (msg.startswith(m) if m[:1]!='!' else not msg.startswith(m[1:])) for c,m,_ in away) else holes if sev=='error' else missed).append(f'{code}\t{p[len(root)+1:]}\t{hit[0][5]}\t{at}\t{msg}')
sfx=f'.{shard}' if of>1 else ''
open(f'{out}/holes{sfx}.txt','w').write(''.join(x+'\n' for x in sorted(holes)));open(f'{out}/later{sfx}.txt','w').write(''.join(x+'\n' for x in sorted(later)));open(f'{out}/missed{sfx}.txt','w').write(''.join(x+'\n' for x in sorted(missed)))
with open(f'{out}/codes{sfx}.tsv','w') as o:
    for c in sorted(codes):
        for k,v in codes[c].items():print(c,k,*v,sep='\t',file=o)
print(len(files),'files,',len(asked),'with a taken body, asked the old checker for',len(todo)-len(left),'left',len(left),dict(n));print('codes seen',len(codes),'core died on',len(died),died[:5]);print('missed warnings',len(missed),dict(collections.Counter(x.split('\t')[0] for x in missed)));print('given by another stage',len(later),dict(collections.Counter(x[:5] for x in later)));print('WRONGLY ACCEPTED (must be 0):',len(holes))
if not any(b for b in bodies.values()):sys.exit('No result: the core answered for no body')
sys.exit(bool(holes))
