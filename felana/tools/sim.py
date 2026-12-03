"""Reference simulator (hypothesis) + checker against dump logs."""
import sys
from parse import parse

class Game:
    def __init__(self, n, edges, s0=0, s1=1):
        self.n = n
        self.adj = [[] for _ in range(n)]
        for a, b in edges:
            self.adj[a].append(b); self.adj[b].append(a)
        self.u = [[0]*n, [0]*n]
        self.t = [[5]*n, [5]*n]
        self.own = [-1]*n
        for p, s in ((0, s0), (1, s1)):
            self.u[p][s] = 5; self.t[p][s] = 4
        self.upd()

    def upd(self):
        for i in range(self.n):
            a, b = self.u[0][i], self.u[1][i]
            if a > b: self.own[i] = 0
            elif b > a: self.own[i] = 1
            else: self.own[i] = -1

    def can(self, p, i):
        return self.t[p][i] > 0 and (self.u[p][i] > 0 or any(self.own[j] == p for j in self.adj[i]))

    def view(self, p):
        q = 1 - p
        return [[self.u[p][i], self.t[p][i], self.u[q][i], self.t[q][i], int(self.can(p, i))] for i in range(self.n)]

    def step(self, m0, m1):
        """m = (list of 5 ids, spread or None)"""
        moves = (m0, m1)
        valid = [[self.can(p, i) for i in range(self.n)] for p in (0, 1)]
        for p in (0, 1):
            touched = set()
            for i in moves[p][0]:
                if 0 <= i < self.n and valid[p][i]:
                    self.u[p][i] += 1; touched.add(i)
            for i in touched: self.t[p][i] -= 1
        self.upd()
        for p in (0, 1):
            s = moves[p][1]
            if s is not None and self.u[p][s] >= 5:
                self.u[p][s] -= 5
                for j in self.adj[s]: self.u[p][j] += 1
        self.upd()
        own = self.own[:]
        for i in range(self.n):
            c = [0, 0]
            for j in self.adj[i]:
                if own[j] >= 0: c[own[j]] += 1
            for p in (0, 1):
                if c[1-p] > c[p] and self.u[p][i] > 0: self.u[p][i] -= 1
        self.upd()

    def score(self):
        return sum(o == 0 for o in self.own), sum(o == 1 for o in self.own)


def conv(out):
    ids = [int(x) for x in out[:5]]
    s = out[5]
    return ids, (None if s == 'NONE' else int(s))

if __name__ == '__main__':
    n, edges, states, mine, theirs = parse(sys.argv[1])
    st0 = states[0]
    s0 = [i for i in range(n) if st0[i][0] > 0][0]
    s1 = [i for i in range(n) if st0[i][2] > 0][0]
    g = Game(n, edges, s0, s1)
    bad = 0
    for t in range(len(states)):
        v = g.view(0)
        if v != states[t]:
            bad += 1
            print('turn', t, 'mismatch')
            for i in range(n):
                if v[i] != states[t][i]: print('  planet', i, 'sim', v[i], 'real', states[t][i], 'deg', len(g.adj[i]))
            if bad > 3: break
            # resync
            for i in range(n):
                g.u[0][i], g.t[0][i], g.u[1][i], g.t[1][i], _ = states[t][i]
            g.upd()
        if t < len(theirs):
            g.step(conv(mine[t]), conv(theirs[t]))
    print('turns', len(states), 'bad', bad)
