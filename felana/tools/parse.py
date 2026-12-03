"""Parse a dump log: returns n, edges, states[t] (list of (mu,mt,ou,ot,ca) for me), moves[t]=(myout, oppout)"""
import sys, re

def parse(path):
    lines = open(path).read().split('\n')
    frames = []  # (agent, stderr_lines, stdout_lines)
    cur = None; mode = None
    for ln in lines:
        m = re.match(r'frame (\d+) agent (\d+)', ln)
        if m:
            cur = [int(m.group(2)), [], []]; frames.append(cur); mode = None; continue
        if ln.startswith('frame') or ln.startswith('result'):
            cur = None; continue
        if cur is None: continue
        s = ln.strip()
        if s.startswith('stderr:'):
            mode = 1; s = s[7:].strip()
        elif s.startswith('stdout:'):
            mode = 2; s = s[7:].strip()
        elif s.startswith('summary') or s.startswith('referee') or s.startswith('error'):
            mode = None; continue
        if mode: cur[mode].append(s)
    n = None; edges = []; states = []; mine = []; theirs = []
    for ag, err, out in frames:
        if ag == 0:
            st = {}
            for s in err:
                p = s.split()
                if not p: continue
                if p[0] == 'N': n = int(p[1])
                elif p[0] == 'E': edges.append((int(p[1]), int(p[2])))
                elif p[0] == 'I': st[int(p[1])] = list(map(int, p[2:7]))
            states.append([st[i] for i in range(n)])
            mine.append(out[:6])
        else:
            theirs.append(out[:6])
    return n, edges, states, mine, theirs
