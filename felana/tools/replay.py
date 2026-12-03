import sys, re
sys.path.insert(0,'.')
from parse import parse
import sim
# parse log with MAP/START in stderr
txt=open(sys.argv[1]).read()
m=re.search(r'MAP ([0-9 ]+)',txt).group(1).split(); st=re.search(r'START (\d+) (\d+)',txt).groups()
n,e=int(m[0]),int(m[1]); v=list(map(int,m[2:])); edges=[(v[2*i],v[2*i+1]) for i in range(e)]
_,_,_,mine,theirs=parse(sys.argv[1]) if False else (0,0,0,[],[])
# reuse frame parsing
lines=txt.split('\n'); frames=[]; cur=None; mode=None
for ln in lines:
    mm=re.match(r'frame (\d+) agent (\d+)',ln)
    if mm: cur=[int(mm.group(2)),[]]; frames.append(cur); mode=None; continue
    if ln.startswith('frame') or ln.startswith('result'): cur=None; continue
    if cur is None: continue
    s=ln.strip()
    if s.startswith('stdout:'): mode=1; s=s[7:].strip()
    elif s.startswith('stderr:') or s.startswith('summary') or s.startswith('referee'): mode=None; continue
    if mode: cur[1].append(s)
mine=[f[1][:6] for f in frames if f[0]==0]; theirs=[f[1][:6] for f in frames if f[0]==1]
g=sim.Game(n,edges,int(st[0]),int(st[1]))
adj=g.adj
verbose=len(sys.argv)>2
for t in range(min(len(mine),len(theirs))):
    c=g.score(); U=[sum(g.u[0]),sum(g.u[1])]
    print(f"t{t} ctrl {c[0]}-{c[1]} units {U[0]}-{U[1]} | me {' '.join(mine[t])} | opp {' '.join(theirs[t])}")
    if verbose and t<int(sys.argv[2]):
        print('   opp units:',{i:(g.u[1][i],g.t[1][i]) for i in range(n) if g.u[1][i]}, 'deg', {i:len(adj[i]) for i in range(n) if g.u[1][i]})
    g.step(sim.conv(mine[t]),sim.conv(theirs[t]))
print('final',g.score(), 'n',n)
