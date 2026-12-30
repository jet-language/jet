# plant.py PACKAGE SEED|confirm [lint] [KIND...]: plants one mistake in every body of PACKAGE the core accepts, about 30 s for some hundred bodies.
#   The old checker says which mistakes are real; each body it finds an error in must be refused by the core. Prints each hole with its text.
#   `confirm` plants only the last run's holes again: one that needed another body's mistake falls away. A hole counts once confirmed.
#   env: JET, RUN as judge.py; SRC (clean tree), MUT (a copy of its Compiler/, overwritten), LIST (core.list). FILES=regex keeps only bodies in those files.
import sys,os,re,json,random,subprocess,collections
pkg,seed=sys.argv[1:3];rest=sys.argv[3:];lint='lint' in rest;only=[x for x in rest if x!='lint'];again=seed=='confirm';rnd=random.Random(0 if again else int(seed))
JET,RUN,SRC,MUT,LIST=(os.environ[k] for k in('JET','RUN','SRC','MUT','LIST'));env=dict(os.environ,JET_TOOLCHAIN_ROOT=MUT)
def core(name,text):
    l=f'{MUT}/{name}.list';open(l,'w').write(text)
    r=subprocess.run([RUN,l,'1','refused'],capture_output=True,text=True,timeout=60,env=env)
    if r.returncode:sys.exit('No result: the core stopped '+r.stderr[:300])
    return [(w[0],int(w[1]),w[2],int(w[3]),int(w[4]),w[5]) for w in map(str.split,r.stdout.splitlines()) if len(w)==6 and w[2][0]=='/']
def sub(pat,rep,whole=False):
    def f(s):
        head=0 if whole else s.find('{')+1
        def ok(x):
            a=s.rfind('\n',0,x.start())+1;b=s[a:x.start()];return x.start()>=head and b.count('"')%2==0 and '//' not in b
        m=[x for x in re.finditer(pat,s,re.M) if ok(x)]
        if not m:return None
        x=rnd.choice(m);return s[:x.start()]+x.expand(rep)+s[x.end():]
    return f
def last(text):
    def f(s):
        j=s.rfind('\n');return None if j<0 else s[:j]+'\n    '+text+s[j:]
    return f
def first(text):
    def f(s):
        i=s.find('\n',s.find('{'));return None if i<0 else s[:i]+'\n    '+text+s[i:]
    return f
def param(then):          # `then` with a parameter that owns or reads a value
    def f(s):
        ps=re.findall(r'(\w+): (?:\[|String|[A-Z])',s[:s.find('{')].split(')')[0]);i=s.find('\n',s.find('{'))
        if not ps or i<0:return None
        return s[:i]+'\n    '+then.replace('P',rnd.choice(ps))+s[i:]
    return f
NAME=r'[a-z_]\w*'
ERR={
 'number for truth':sub(r'\b(true|false)\b','7'),
 'text for number':sub(r'(?<![\w.{\[])\d+(?![\w.\]])','"t"'),
 'unknown name':sub(rf'(?<=[ (])({NAME})(?=[.),\]])',r'zz_\1'),
 'no write mark':sub(rf'(?<=[ (])\^({NAME})(?=[,)])',r'\1'),
 'write mark added':sub(rf'(?<=\()({NAME})(?=[,)])',r'^\1'),
 'take mark added':sub(rf'(?<=[ (])({NAME})(?=[,)])',r'^^\1'),
 'binding not changeable':sub(rf'^(\s*)\^({NAME}: )',r'\1\2'),
 'extra argument':sub(rf'(?<=\w)\(({NAME})\)',r'(\1, 1)'),
 'missing argument':sub(rf'(?<=\w)\((\^?{NAME}), ',r'('),
 'arguments swapped':sub(rf'(?<=\w)\(({NAME}), ({NAME})\)',r'(\2, \1)'),
 'unknown field':sub(r'(?<=\w)\.([a-z]\w*)(?![\w(])',r'.zz_\1'),
 'field dropped':sub(r'(?<=\w)\.([a-z]\w*)(?=[ ),]|$)',''),
 'unknown method':sub(r'(?<=\w)\.([a-z]\w*)\(',r'.zz_\1('),
 'unknown case':sub(r'(?<=[ (])\.([A-Z]\w*)',r'.Zz\1'),
 'case removed':sub(r'^\s*\.[A-Z]\w*(?:\([^)\n]*\))? -> [^{\n]*\n',''),
 'else for a case':sub(r'^(\s*)\.[A-Z]\w*(?:\(_\))?( -> [^\n]*\n\s*\}$)',r'\1else\2'),
 'copy removed':sub(r'\.copy\(\)',''),
 'move removed':sub(r'\.move\(\)',''),
 'move added':sub(rf'(?<=[ (])({NAME}(?:\.{NAME})?)(?=[,)]|$)',r'\1.move()'),
 'no fallback':sub(r' \?\? [\w.{}]+',''),
 'error path missing':sub(r'(?<=\))!(?=\s|\)|$)',''),
 'error path added':sub(r'(?<=\))$','!'),
 'number too big':sub(r'\b(U8|I8|U16|I16|U32|I32)\{\d+\}',r'\1{99999999999}'),
 'other sized type':sub(r'\bU(8|32)\{',r'U16{'),
 'sized type dropped':sub(rf'\b[UI](?:8|16|32|64)\{{({NAME})\}}',r'\1'),
 'result type':sub(r'-> (?:Int|Bool|U32|String) \{','-> Float {',True),
 'result missing':sub(r'\) -> [\w\[\]?.]+ \{',') {',True),
 'text compared':sub(r' (==|!=|<|>=) (\w+)(?=[ )])',r' \1 "t"'),
 'other operator':sub(r' (\+|-|==|<|&&|\|\|) ',lambda:0) if 0 else sub(r' (?:&&|\|\|) ',' + '),
 'last value lost':last('zz_last: 1'),
 'return left out':sub(r'\breturn [^\n}]+','return'),
 'condition a number':sub(r'\bif ([^\n{=<>]+) \{','if 3 {'),
 'jump outside loop':first('break'),
 'name bound twice':sub(rf'^(\s*)(\^?{NAME}: [^\n]*[^\n{{(,\[])$',r'\1\2\n\1\2'),
 'parameter written':param('P = P'),
 'parameter given away':param('^zz_v: [P]\n    zz_v.clear()'),
 'parameter taken twice':param('zz_a: P.move()\n    zz_b: P.move()\n    zz_c: [zz_a, zz_b].len()'),
 'local changed in view':sub(rf'^(\s*)({NAME}): ({NAME})\.({NAME})$',r'\1\2: \3.\4\n\1\3.\4 = \2'),
 'list grown in its loop':sub(rf'^(\s*)(loop \w+ in )({NAME}[\w.]*) \{{$',r'\1\2\3 {\n\1    \3.push(\3[0])'),
 'list cleared in its loop':sub(rf'^(\s*)(loop \w+ in )({NAME}[\w.]*) \{{$',r'\1\2\3 {\n\1    \3.clear()'),
 'used after it was given':sub(rf'^(\s*)({NAME}[\w.]*)\.push\(({NAME})\)$',r'\1\2.push(\3)\n\1\2.push(\3)'),
 'given in a loop':sub(rf'^(\s*)({NAME}[\w.]*)\.push\(({NAME})\)$',r'\1loop _ in 0..<2 { \2.push(\3) }'),
 'given then read':sub(rf'^(\s*)({NAME}[\w.]*)\.push\(({NAME}[\w.]*)\)$',r'\1\2.push(\3)\n\1zz_r: \3\n\1\2.push(zz_r)'),
 'view outlives its owner':first('^zz_view: [0][0..<1]\n    loop _ in 0..<1 {\n        zz_own: [Int]{1, 2}\n        zz_view = zz_own[0..<1]\n    }\n    print(zz_view.len())'),
}
LINT={
 'needless changeable':sub(rf'^(\s+)({NAME}: (?!.*->))',r'\1^\2'),
 'unread local':first('zz_unread: 1'),
 'unread changeable':first('^zz_unread: 1\n    zz_unread = 2'),
 'needless copy':sub(r'(?<=\))$','.copy()'),
 'value dropped':sub(rf'^(\s+)({NAME})\.push\(',r'\1\2.len()\n\1\2.push('),
 'code after return':sub(r'^(\s+)(return [^\n]*)$',r'\1\2\n\1return'),
 'needless return':sub(rf'\n(\s+)({NAME}[\w.()]*)\n\}}$',r'\n\1return \2\n}'),
 'compared with true':sub(rf'if ({NAME}) \{{',r'if \1 == true {'),
 'same case twice':sub(r'^(\s*\.[A-Z]\w* -> [^{\n]*\n)',r'\1\1'),
 'assigned to itself':sub(rf'^(\s+)({NAME}) = [^\n]*$',r'\1\2 = \2'),
 'needless type':sub(rf'^(\s+\^?{NAME}): (\d+)$',r'\1: Int{{\2}}'.replace('{{','{').replace('}}','}')),
 'needless parentheses':sub(rf'\bif ({NAME}) \{{',r'if (\1) {'),
 'loop never repeats':sub(r'^(\s*)(loop [^\n]*\{)$',r'\1\2\n\1    if true { break }'),
}
kinds=LINT if lint else ERR
if only:kinds={k:v for k,v in kinds.items() if any(o in k for o in only)}
# start clean: put back what the last run changed
state=f'{MUT}/changed.txt'
for f in open(state).read().split() if os.path.exists(state) else []:open(f'{MUT}/Compiler/{f}','wb').write(open(f'{SRC}/Compiler/{f}','rb').read())
listing=open(LIST).read().replace(SRC+'/',MUT+'/')
keep=re.compile(os.environ.get('FILES','.'));fun=collections.defaultdict(list)
for a,_,p,s,e,name in core('clean',listing):
    if a=='taken' and f'/Compiler/{pkg}/' in p and keep.search(p):fun[p].append((s,e,name))
old_holes={(f,name,o):(k,new) for k,f,name,o,new in json.load(open(f'{MUT}/holes.json'))} if again else {}
planted={};n=collections.Counter();changed=[]
for p,fs in fun.items():
    t=open(p,'rb').read();parts=[];at=0;shift=0;hit=False
    for s,e,name in sorted(fs):
        if s<at:continue
        old=t[s:e].decode();new=None
        if again:
            if (p.split('/Compiler/')[-1],name,old) in old_holes:k,new=old_holes[p.split('/Compiler/')[-1],name,old]
        else:
          for k in sorted(kinds,key=lambda k:(n[k],rnd.random())):
            new=kinds[k](old)
            if new and new!=old:break
            new=None
        parts.append(t[at:s])
        if new:
            n[k]+=1;hit=True;b=new.encode();planted[p,s+shift]=(k,name,old,new,s+shift+len(b))
        b=(new or old).encode();parts.append(b);shift+=len(b)-(e-s);at=e
    parts.append(t[at:])
    if hit:open(p,'wb').write(b''.join(parts));changed.append(p.split('/Compiler/',1)[1])
open(state,'w').write('\n'.join(changed))
if again and not old_holes:sys.exit('nothing to confirm')
if not planted:sys.exit('No result: nothing planted')
rows=core('planted',listing)
r=subprocess.run([JET,'check','--threads',os.environ.get('THREADS','2'),'--json','--keep-going','.'],cwd=f'{MUT}/Compiler/{pkg}',capture_output=True,timeout=100,env=env)
try:reports=json.loads(r.stdout)['reports']
except Exception:sys.exit(f'No result: old checker rc {r.returncode} '+(r.stdout+r.stderr).decode(errors='replace')[-500:])
bad=collections.defaultdict(list);strange=collections.Counter()
for x in reports:
    s=x.get('span') or {};f=os.path.normpath(f'{MUT}/Compiler/{pkg}/'+(s.get('file') or '?'))
    if x['severity']=='error' or lint:bad[f].append((s.get('start',-1),x['code'],x['severity'],x['message']))
    if x['severity']=='error' and f'/Compiler/{pkg}/' not in f:strange[x['code']]+=1
if strange:sys.exit(f'No result: errors outside the package {dict(strange)}')
tally=collections.defaultdict(collections.Counter);holes=[]
for a,why,p,s,e,name in rows:
    if f'/Compiler/{pkg}/' not in p:continue
    here=sorted({(c,m[:110]) for at,c,sev,m in bad[p] if s<=at<e});k=planted.get((p,s),(None,))[0]
    if k:tally[k]['real, refused' if here and a!='taken' else 'HOLE' if here else 'harmless, taken' if a=='taken' else 'harmless, refused']+=1
    if a=='taken' and here:holes.append((k or 'not planted here',p.split('/Compiler/')[-1],name,here,planted.get((p,s),(0,0,'',''))))
if len(tally)==0:sys.exit('No result: planted bodies not found again')
for k,c in sorted(tally.items()):print(f'{k:26}',dict(c))
total=sum(tally.values(),collections.Counter());print(len(planted),'planted, seed',seed,dict(total),'reports',len(reports))
import difflib
if not again:json.dump([(k,f,name,pl[2],pl[3]) for k,f,name,here,pl in holes if pl[2]],open(f'{MUT}/holes.json','w'))
for k,f,name,here,pl in holes[:int(os.environ.get('SHOW','25'))]:
    print(f'\nHOLE [{k}] {f} {name}: {here[:2]}')
    if pl[2]:print('\n'.join(l for l in difflib.unified_diff(pl[2].split('\n'),pl[3].split('\n'),lineterm='',n=2) if l[:3] not in('---','+++','@@ '))[:700])
print('WRONGLY ACCEPTED (must be 0):',len(holes))
if not again and not total['real, refused']+total['HOLE']:sys.exit('No result: the old checker found no planted mistake')
sys.exit(bool(holes))
