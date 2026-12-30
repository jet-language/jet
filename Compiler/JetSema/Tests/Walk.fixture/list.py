# list.py COMPILER_DIR PACKAGE... : one row a source file, `path package module`, as run.jet reads it
import sys,re,os
root=sys.argv[1]
for p in sys.argv[2:]:
    d=f'{root}/{p}'
    top=[f for f in (os.listdir(d) if os.path.isdir(d) else []) if f.endswith('.jet') and f!='package.jet']
    for t in top:
        s=open(f'{d}/{t}').read();name=t[:-4];files=dict(re.findall(r'^\s*(\w+): "([^"]+\.jet)"',s,re.M));alias={v:k for k,v in re.findall(r'^(\w+): (\w+)$',s,re.M)}
        for k,f in files.items():
            if k in alias and os.path.exists(f'{d}/{f}'): print(f'{d}/{f}',name,alias[k])
