import sys, re, glob, collections
import sim
def load(path):
    txt=open(path).read()
    m=re.search(r'MAP ([0-9 ]+)',txt); st=re.search(r'START (\d+) (\d+)',txt)
    if not m or not st: return None
    m=m.group(1).split(); n,e=int(m[0]),int(m[1]); v=list(map(int,m[2:]))
    edges=[(v[2*i],v[2*i+1]) for i in range(e)]
    frames=[]; cur=None; mode=None
    for ln in txt.split('\n'):
        mm=re.match(r'frame (\d+) agent (\d+)',ln)
        if mm: cur=[int(mm.group(2)),[]]; frames.append(cur); mode=None; continue
        if ln.startswith('frame') or ln.startswith('result'): cur=None; continue
        if cur is None: continue
        s=ln.strip()
        if s.startswith('stdout:'): mode=1; s=s[7:].strip()
        elif s.startswith('stderr:') or s.startswith('summary') or s.startswith('referee'): mode=None; continue
        if mode: cur[1].append(s)
    mine=[f[1][:6] for f in frames if f[0]==0]; theirs=[f[1][:6] for f in frames if f[0]==1]
    sc=re.search(r'scores: 0=(-?\d+) 1=(-?\d+)',txt)
    return n,edges,int(st.group(1)),int(st.group(2)),mine,theirs,sc
if __name__=='__main__':
  C=collections.Counter(); D=collections.Counter()
  for path in glob.glob('logs/*.txt'):
      r=load(path)
      if not r: continue
      n,edges,s0,s1,mine,theirs,sc=r
      g=sim.Game(n,edges,s0,s1)
      for t in range(min(len(mine),len(theirs))):
          ids,sp=sim.conv(theirs[t]); q=1
          distinct=len(set(ids)); C['moves']+=1; C[f'distinct{distinct}']+=1
          frac=t/n; ph='early' if frac<0.2 else 'mid' if frac<0.7 else 'late'
          for i in set(ids):
              if not g.can(1,i): C['invalid']+=1; continue
              o=g.own[i]; kind='own' if o==1 else 'neutral' if o==-1 else 'enemy'
              D[(ph,'tgt',kind)]+=1
          if sp is not None:
              ok = g.u[1][sp]+ids.count(sp)*g.can(1,sp) >= 5
              C['spread_try']+=1; C['spread_ok']+=ok
              D[(ph,'spread_from_assigned', sp in ids)]+=1
              D[(ph,'spread_deg', len(g.adj[sp]))]+=1
          else: D[(ph,'nospread')]+=1
          g.step(sim.conv(mine[t]),sim.conv(theirs[t]))
  print(C)
  for k in sorted(D, key=str): print(k, D[k])
