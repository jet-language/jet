# tests.py TESTS OUT [FAULTS...]: runs every program of Tests/*/ok, Tests/*/no and the fault folders through the walk
# ok/: every function accepted. no/: every function named wrong... refused and every other accepted, so a test can't pass for the wrong reason.
# A negative without a marked target can be judged only if it has a single body.
# The separate fault-folder smoke tests are never counted as targeted comparisons.
import sys,os,subprocess,collections
from concurrent.futures import ThreadPoolExecutor
tests,out=sys.argv[1:3];files=[]
for root in sys.argv[1:2]+sys.argv[3:]:
    if not os.path.isdir(root):sys.exit(f'Missing fixture directory: {root}')
    for d,children,fs in os.walk(root):
        children[:]=[child for child in children if child!='.jet']
        for f in fs:
            p=os.path.join(d,f)
            if f.endswith('.jet') and f!='package.jet' and (root!=tests or os.path.basename(d) in('ok','no')):files.append(('fault' if root!=tests else os.path.basename(d),p))
if not files:sys.exit('No fixtures found')
def one(x):
    kind,p=x;l=f'{out}/one.{abs(hash(p))}.txt';open(l,'w').write(f'{p} test main\n')
    try:r=subprocess.run([out+'/bin/run',l,'1',os.environ.get('WALK_MODE','refused')],capture_output=True,text=True,timeout=20)
    except subprocess.TimeoutExpired:return kind,p,'timed out'
    finally:os.remove(l)
    fs=[(w[0],w[1],w[5]) for w in map(str.split,r.stdout.splitlines()) if len(w)==6 and w[0] in('taken','refused') and w[2]==p]
    lines=r.stdout.splitlines()
    summary=lines[-1].split() if lines else []
    if r.returncode or not fs or len(summary)!=6 or summary[:5]!=['taken',str(sum(a=='taken' for a,_,_ in fs)),'of',str(len(fs)),'nodes']:
        return kind,p,f'unproven rc {r.returncode}, incomplete functions '+r.stderr[:100].replace('\n',' ')
    why=' '.join(f'{n}:{y}' for a,y,n in fs if a=='refused')
    if kind=='ok':return kind,p,'REFUSED '+why if why else ''
    named=[f for f in fs if f[2].startswith('wrong')]
    if kind=='no' and named:
        bad=[n for a,_,n in named if a=='taken'];other=[f'{n}:{y}' for a,y,n in fs if a=='refused' and not n.startswith('wrong')]
        return kind,p,('WRONGLY ACCEPTED '+' '.join(bad) if bad else 'refused for another reason too '+' '.join(other) if other else '')
    if kind=='no':
        if len(fs)!=1:
            return kind,p,'unproven ambiguous negative without a named target'
        return kind,p,'' if why else 'WRONGLY ACCEPTED '+fs[0][2]
    return 'loose '+kind,p,'' if why else 'WRONGLY ACCEPTED'
with ThreadPoolExecutor(3) as t:res=list(t.map(one,sorted(files)))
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
