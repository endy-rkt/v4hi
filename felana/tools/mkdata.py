# dataset: expert (agent 1 in logs) moves, expressed as player 0
import glob, sim
from study import load
out=open('teach.txt','w'); cnt=0
for path in glob.glob('logs/*.txt'):
    if '/b_' in path and False: pass
    r=load(path)
    if not r: continue
    n,edges,s0,s1,mine,theirs,sc=r
    g=sim.Game(n,edges,s0,s1)
    out.write('G %d %d %s\n'%(n,len(edges),' '.join('%d %d'%e for e in edges)))
    for t in range(min(len(mine),len(theirs))):
        em=sim.conv(theirs[t]); mm=sim.conv(mine[t])
        f=lambda m: ' '.join(map(str,m[0]))+' '+str(-1 if m[1] is None else m[1])
        # swap: expert = player 0
        out.write('P %d %s %s %s %s %s %s\n'%(t,' '.join(map(str,g.u[1])),' '.join(map(str,g.t[1])),' '.join(map(str,g.u[0])),' '.join(map(str,g.t[0])),f(em),f(mm)))
        cnt+=1
        g.step(mm,em)
print(cnt,'positions')
