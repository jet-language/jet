# tests.py TESTS OUT [FAULTS...]: runs every program of Tests/*/ok, Tests/*/no and the fault folders through the walk
# ok/: every function accepted. no/: every function named wrong... refused and every other accepted, so a test can't pass for the wrong reason.
# A negative without a marked target can be judged only if it has a single body.
# The separate fault-folder smoke tests are never counted as targeted comparisons.
import sys,os,re,subprocess,collections
tests,out=sys.argv[1:3];files=[]
for root in sys.argv[1:2]+sys.argv[3:]:
    if not os.path.isdir(root):sys.exit(f'Missing fixture directory: {root}')
    for d,children,fs in os.walk(root):
        children[:]=[child for child in children if child!='.jet']
        for f in fs:
            p=os.path.join(d,f)
            if f.endswith('.jet') and f!='package.jet' and (root!=tests or os.path.basename(d) in('ok','no')):files.append(('fault' if root!=tests else os.path.basename(d),p))
# Refused/no holds one program for each message code. Those another stage gives (elsewhere.tsv) say nothing about a body.
away={l.split('\t')[0] for l in open(tests+'/Refused/elsewhere.tsv') if l[0]!='#' and '\t!' not in l} if os.path.exists(tests+'/Refused/elsewhere.tsv') else set()
files=[(k,p) for k,p in files if not('/Refused/no/' in p and os.path.basename(p)[:5] in away)]
if sum(k!='fault' for k,p in files)<1270:sys.exit('Incomplete Walk corpus')
def rows(lines):return [(w[0],w[1],w[5],w[2]) for w in map(str.split,lines) if len(w)==6 and w[0] in('taken','told','refused') and w[2]!='of']
# Most programs share one run, each a package of its own. One that sets a switch of the whole program (external_close, memory_linked,
# written_equality, late_collision for a wrong map key, in Program.jet) runs alone, or it would change its neighbours' answers: a new switch there needs its word in WIDE;
# so does every program when the shared run stops or its count is wrong.
WIDE=re.compile(rb'Close|core\.mem|impl |InvalidMapKey')
together={}
if os.environ.get('WALK_MODE','refused')=='refused':
    ps=[p for _,p in files if ' ' not in p and not WIDE.search(open(p,'rb').read())];l=f'{out}/together.txt';open(l,'w').write(''.join(f'{p} t{i} main\n' for i,p in enumerate(ps)))
    try:
        r=subprocess.run([out+'/bin/run',l,'1','refused'],capture_output=True,text=True,timeout=60);got=rows(r.stdout.splitlines());summary=(r.stdout.splitlines() or [''])[-1].split()
        if r.returncode==0 and summary[:5]==['taken',str(sum(g[0]!='refused' for g in got)),'of',str(len(got)),'nodes']:
            for g in got:together.setdefault(g[3],[]).append(g[:3])
    except subprocess.TimeoutExpired:pass
def one(x):
    kind,p=x
    if p in together:return judge(kind,p,together[p])
    l=f'{out}/one.{abs(hash(p))}.txt';open(l,'w').write(f'{p} test main\n')
    try:r=subprocess.run([out+'/bin/run',l,'1',os.environ.get('WALK_MODE','refused')],capture_output=True,text=True,timeout=20)
    except subprocess.TimeoutExpired:return kind,p,'timed out'
    finally:os.remove(l)
    fs=[(w[0],w[1],w[5]) for w in map(str.split,r.stdout.splitlines()) if len(w)==6 and w[0] in('taken','told','refused') and w[2]==p]
    lines=r.stdout.splitlines()
    summary=lines[-1].split() if lines else []
    if r.returncode or not fs or len(summary)!=6 or summary[:5]!=['taken',str(sum(a!='refused' for a,_,_ in fs)),'of',str(len(fs)),'nodes']:
        return kind,p,f'unproven rc {r.returncode}, incomplete functions '+r.stderr[:100].replace('\n',' ')
    return judge(kind,p,fs)
def judge(kind,p,fs):
    # the core refuses a generic function's own body by design (190); its calls are what a case tries
    own={m.decode() for m in re.findall(rb'^(\w+): fn<',open(p,'rb').read(),re.M)};fs=[f for f in fs if f[:2]!=('refused','190') or f[2] not in own or f[2].startswith('wrong')]
    # and a body in assembler (400)
    asm={m.decode() for m in re.findall(rb'FFI\(asm\)\]\n(\w+):',open(p,'rb').read())};fs=[f for f in fs if f[:2]!=('refused','400') or f[2] not in asm or f[2].startswith('wrong')]
    why=' '.join(f'{n}:{y}' for a,y,n in fs if a!='taken')
    if kind=='ok':return kind,p,'REFUSED '+why if why else ''
    named=[f for f in fs if f[2].startswith('wrong')]
    if kind=='no' and named:
        if b'InvalidMapKey' in open(p,'rb').read():fs=[f for f in fs if f[:2]!=('refused','190') or f in named] # it refuses the whole program
        bad=[n for a,_,n in named if a=='taken'];other=[f'{n}:{y}' for a,y,n in fs if a!='taken' and not n.startswith('wrong')]
        return kind,p,('WRONGLY ACCEPTED '+' '.join(bad) if bad else 'refused for another reason too '+' '.join(other) if other and '/Refused/' not in p else '')
    if kind=='no':
        if len(fs)!=1:
            return kind,p,'unproven ambiguous negative without a named target'
        return kind,p,'' if why else 'WRONGLY ACCEPTED '+fs[0][2]
    return 'loose '+kind,p,'' if why else 'WRONGLY ACCEPTED'
res=list(map(one,sorted(files)))
n=collections.Counter()
for k,p,b in res:
    n[k,'wrong' if b else 'right']+=1
    if b:print(f'{k:10} {"/".join(p.split("/")[-3:])}: {b}')
print(dict(n))
print('programs wrongly accepted (must be 0):',sum('WRONGLY' in b for _,_,b in res))
if any(b.startswith(('unproven','timed out')) for _,_,b in res):
    sys.exit('No result: incomplete fixture runs')
if any(b.startswith('WRONGLY ACCEPTED') for _,_,b in res):
    sys.exit('A targeted negative was accepted')

if any(b for k,p,b in res if k!='fault'):
    sys.exit('Walk fixture mismatch')
