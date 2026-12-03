// ODC Champions 2026 Qualifications - planet control bot (v16: simultaneous-move matrix + unit margins + attrition settling)
#pragma GCC optimize("O3,unroll-loops")
#include <bits/stdc++.h>
using namespace std;

const int MAXN = 96;
double VOR = 0.5;
double DEGW = 0.08;
double TOL0 = 0.075, TOLK = 0.04;
double UNITW = 0.002;
double ALPHA = 1.0;
double NSRC = 13;
double NSTACK = 10;
double MIX = 0;
double WPRED = 0.25;
double TIMEX = 0;
double MARG = 0.45, MCAP = 5;
double SPB = 0;
double STACKSRC = 0;
double ATTW = 0;
double ATTH = 4;
double SETTLE = 3;
double OPENB = 1.5;   // v17: opening Voronoi-territory boost (race for frontier early)
double OPENT = 12;    // v17: number of opening turns the boost applies to
double SETTLEX = 2;   // v18: extra attrition-settling steps on big maps (see slow erosion)
double SETTLEN = 60;  // v18: map size at/above which SETTLEX kicks in
double BIGMW = 2.0;   // v19 RESTORED: big-map margin boost — v19 was our best arena result (rank 56, 75% WR)
double BIGMN = 55;    // v19: map size at/above which big-map tweaks apply
double BIGOPEN = 12;  // v20 reverted (opening extension didn't help); inert at 12
double MARGSAFE = 0.3;// v21: adopted from teammate v16c (79% WR) — cut margin value on planets the
                      //      enemy can't touch (anti-waste; spend units where it's contested)
static void env(const char* k, double& v) { if (const char* e = getenv(k)) v = atof(e); }

int N, E;
int adj[MAXN][MAXN], deg[MAXN];
int U[2][MAXN], T[2][MAXN], canA[2][MAXN];
int turnNo = 0;
bool lastTurn = false;
chrono::steady_clock::time_point t0;
static inline double elapsed() { if (TIMEX > 1) return 0; return chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count(); }
static inline int ctrl(int m, int o) { return m > o ? 1 : (o > m ? -1 : 0); }

double evaluate(const int* m, const int* o) {
    int c[MAXN], m2[MAXN], o2[MAXN], c2[MAXN];
    for (int i = 0; i < N; i++) c[i] = ctrl(m[i], o[i]);
    long tm = 0, to = 0;
    for (int i = 0; i < N; i++) {
        int mine = 0, theirs = 0; const int* a = adj[i];
        for (int k = 0; k < deg[i]; k++) { int cj = c[a[k]]; mine += cj > 0; theirs += cj < 0; }
        m2[i] = m[i] - (theirs > mine && m[i] > 0);
        o2[i] = o[i] - (mine > theirs && o[i] > 0);
        tm += m2[i]; to += o2[i];
    }
    if (tm == 0) return -1e6;
    if (to == 0) return 1e6;
    for (int i = 0; i < N; i++) c2[i] = ctrl(m2[i], o2[i]);
    // v18: deeper settling on big maps so slow (20+ turn) erosion of an over-extended
    // frontier is visible — the eval then stops over-expanding and holds its lead.
    int settleDepth = (int)SETTLE + (N >= (int)SETTLEN ? (int)SETTLEX : 0);
    int ks = lastTurn ? 0 : min<int>(settleDepth, N - turnNo - 1);
    for (int st = 0; st < ks; st++) {
        int m3[MAXN], o3[MAXN];
        for (int i = 0; i < N; i++) {
            int mine = 0, theirs = 0; const int* a = adj[i];
            for (int k = 0; k < deg[i]; k++) { int cj = c2[a[k]]; mine += cj > 0; theirs += cj < 0; }
            m3[i] = m2[i] - (theirs > mine && m2[i] > 0);
            o3[i] = o2[i] - (mine > theirs && o2[i] > 0);
        }
        tm = to = 0;
        for (int i = 0; i < N; i++) { m2[i] = m3[i]; o2[i] = o3[i]; tm += m2[i]; to += o2[i]; c2[i] = ctrl(m2[i], o2[i]); }
        if (tm == 0) return -1e6;
        if (to == 0) return 1e6;
    }
    if (lastTurn) { double s = 0; for (int i = 0; i < N; i++) s += c2[i]; return s; }
    int dm[MAXN], dop[MAXN], q[MAXN];
    for (int side = 1; side >= -1; side -= 2) {
        int* dist = side == 1 ? dm : dop;
        int h = 0, t = 0;
        for (int i = 0; i < N; i++) { dist[i] = 1000; if (c2[i] == side) { dist[i] = 0; q[t++] = i; } }
        while (h < t) {
            int u = q[h++], du = dist[u] + 1; const int* a = adj[u];
            for (int k = 0; k < deg[u]; k++) { int v = a[k]; if (dist[v] > du) { dist[v] = du; q[t++] = v; } }
        }
    }
    double s = 0;
    if (ATTW > 0) {
        double hz = min<double>(ATTH, N - turnNo);
        for (int i = 0; i < N; i++) {
            int mine = 0, theirs = 0; const int* a = adj[i];
            for (int k = 0; k < deg[i]; k++) { int cj = c2[a[k]]; mine += cj > 0; theirs += cj < 0; }
            if (theirs > mine && m2[i] > 0) s -= ATTW * min<double>(m2[i], hz);
            if (mine > theirs && o2[i] > 0) s += ATTW * min<double>(o2[i], hz);
        }
    }
    // Opening land-grab: race harder for neutral frontier in the first OPENT turns.
    // Attrition settling above still runs, so this does not reward indefensible grabs.
    double vorNow = VOR * (turnNo <= (int)OPENT ? OPENB : 1.0);
    // v19: on big maps value defensible margins more — prefer fewer thick holdings over
    // thin flippable breadth, which attrition grinds down over the long game.
    double margNow = MARG * (N >= (int)BIGMN ? BIGMW : 1.0);
    for (int i = 0; i < N; i++) {
        if (c2[i]) {
            double mw = margNow;
            // v21 (from v16c): a planet the enemy can't touch (no enemy on it or any neighbour)
            // doesn't need thick margins — cut its margin value so units go where it's contested.
            // Guarded to N<BIGMN: on big maps the extra neighbour scan × matrix blows the 50ms
            // limit (measured 73ms on 81p), so big maps fall back to safe v19 behaviour.
            if (MARGSAFE < 1.0 && N < (int)BIGMN) {
                bool thr = (c2[i] > 0 ? o2[i] : m2[i]) > 0;
                const int* a = adj[i];
                for (int k = 0; k < deg[i] && !thr; k++) {
                    int j = a[k];
                    thr = c2[j] == -c2[i] || (c2[i] > 0 ? o2[j] : m2[j]) > 0;
                }
                if (!thr) mw *= MARGSAFE;
            }
            s += c2[i] * (1.0 + DEGW * deg[i] + mw * min<double>(abs(m2[i] - o2[i]) - 1, MCAP));
        }
        else if (dm[i] < dop[i]) s += vorNow; else if (dop[i] < dm[i]) s -= vorNow;
    }
    return s + UNITW * (tm - to);
}

struct Plan { vector<int> picks; int spread = -1; int res[MAXN]; };

static void applyPlan(int me, Plan& p) {
    for (int i = 0; i < N; i++) p.res[i] = U[me][i];
    for (int x : p.picks) p.res[x]++;
    if (p.spread >= 0) { p.res[p.spread] -= 5; for (int _k = 0, j; _k < deg[p.spread] && ((j = adj[p.spread][_k]), true); _k++) p.res[j]++; }
}

static Plan greedy(int me, const int* o, int s, int st, double hardStop) {
    int m[MAXN];
    for (int i = 0; i < N; i++) m[i] = U[me][i];
    const int* myT = T[me]; const int* can = canA[me];
    auto evalWith = [&]() {
        if (s >= 0 && m[s] >= 5) {
            m[s] -= 5; for (int _k = 0, j; _k < deg[s] && ((j = adj[s][_k]), true); _k++) m[j]++;
            double v = evaluate(m, o);
            m[s] += 5; for (int _k = 0, j; _k < deg[s] && ((j = adj[s][_k]), true); _k++) m[j]--;
            return v;
        }
        return evaluate(m, o);
    };
    Plan P; bool used[MAXN] = {}; int remaining = 5;
    if (st >= 0) { m[st] += 5; used[st] = true; remaining = 0; P.picks.assign(5, st); }
    if (s >= 0 && m[s] < 5) {
        int need = 5 - m[s];
        m[s] += need; used[s] = true; remaining -= need;
        P.picks.assign(need, s);
    }
    double base = evalWith();
    while (remaining > 0 && elapsed() < hardStop) {
        double bestRate = -1e18, bestVal = base; int bp = -1, bk = 0;
        for (int p = 0; p < N; p++) {
            if (!can[p]) continue;
            if ((p & 7) == 0 && elapsed() > hardStop) break;
            double tolCost = (used[p] || lastTurn) ? 0.0 : TOL0 + TOLK * (5 - myT[p]);
            for (int k = 1; k <= remaining; k++) {
                m[p] += k;
                double v = evalWith();
                m[p] -= k;
                double rate = (v - base - tolCost) / k;
                if (rate > bestRate + 1e-9) { bestRate = rate; bp = p; bk = k; bestVal = v; }
            }
        }
        if (bp < 0) break;
        m[bp] += bk; used[bp] = true;
        for (int k = 0; k < bk; k++) P.picks.push_back(bp);
        remaining -= bk; base = bestVal;
    }
    if (P.picks.empty()) for (int p = 0; p < N; p++) if (can[p]) { P.picks.push_back(p); break; }
    while (!P.picks.empty() && (int)P.picks.size() < 5) P.picks.push_back(P.picks.back());
    int tmp[MAXN] = {}; for (int i = 0; i < N; i++) tmp[i] = U[me][i];
    for (int x : P.picks) tmp[x]++;
    P.spread = (s >= 0 && tmp[s] >= 5) ? s : -1;
    applyPlan(me, P);
    return P;
}

static vector<Plan> genPlans(int me, const int* vs, double hardStop) {
    int op = 1 - me;
    vector<Plan> plans;
    plans.push_back(greedy(me, vs, -1, -1, hardStop));
    vector<pair<double,int>> cand, stk;
    for (int p = 0; p < N; p++) {
        if (canA[me][p] || U[me][p] >= 5) {
            double pot = 0;
            for (int _k = 0, j; _k < deg[p] && ((j = adj[p][_k]), true); _k++) pot += (U[me][j] <= U[op][j] && U[me][j] + 1 > U[op][j]) ? 1.0 : (U[me][j] > U[op][j] ? 0.2 : 0.0);
            if (U[me][p] >= 5 || canA[me][p]) cand.push_back({pot, p});
        }
        if (canA[me][p]) {
            bool contested = U[op][p] > 0 || canA[op][p];
            if (contested) stk.push_back({(double)deg[p] + U[op][p], p});
        }
    }
    sort(cand.rbegin(), cand.rend());
    for (int i = 0; i < (int)cand.size() && i < (int)NSRC; i++) {
        if (elapsed() > hardStop) break;
        plans.push_back(greedy(me, vs, cand[i].second, -1, hardStop));
    }
    if (STACKSRC > 0) {
        vector<int> tried;
        for (int i = 0; i < (int)cand.size() && i < (int)NSRC; i++) tried.push_back(cand[i].second);
        vector<pair<int,int>> stacks;
        for (int p = 0; p < N; p++)
            if (U[me][p] >= 5 && find(tried.begin(), tried.end(), p) == tried.end()) stacks.push_back({U[me][p], p});
        sort(stacks.rbegin(), stacks.rend());
        for (int i = 0; i < (int)stacks.size() && i < (int)STACKSRC; i++) {
            if (elapsed() > hardStop) break;
            plans.push_back(greedy(me, vs, stacks[i].second, -1, hardStop));
        }
    }
    sort(stk.rbegin(), stk.rend());
    for (int i = 0; i < (int)stk.size() && i < (int)NSTACK; i++) {
        if (elapsed() > hardStop) break;
        plans.push_back(greedy(me, vs, -1, stk[i].second, hardStop));
    }
    return plans;
}

int main() {
    env("VOR",VOR); env("DEGW",DEGW); env("TOL0",TOL0); env("TOLK",TOLK); env("UNITW",UNITW);
    env("ALPHA",ALPHA); env("NSRC",NSRC); env("NSTACK",NSTACK); env("NOTIME",TIMEX); env("MIX",MIX); env("WPRED",WPRED); env("MARG",MARG); env("MCAP",MCAP); env("SPB",SPB); env("STACKSRC",STACKSRC); env("ATTW",ATTW); env("SETTLE",SETTLE); env("ATTH",ATTH); env("OPENB",OPENB); env("OPENT",OPENT); env("SETTLEX",SETTLEX); env("SETTLEN",SETTLEN); env("BIGMW",BIGMW); env("BIGMN",BIGMN);
    env("BIGOPEN",BIGOPEN); env("MARGSAFE",MARGSAFE); if (TIMEX > 0.5) TIMEX = 2;
    cin >> N >> E;
    // v20: big maps have a long neutral phase — keep racing for frontier well past turn 12.
    if (N >= (int)BIGMN && OPENT < BIGOPEN) OPENT = BIGOPEN;
    for (int i = 0; i < E; i++) { int a, b; cin >> a >> b; adj[a][deg[a]++] = b; adj[b][deg[b]++] = a; }
    while (true) {
        for (int i = 0; i < N; i++)
            if (!(cin >> U[0][i] >> T[0][i] >> U[1][i] >> T[1][i] >> canA[0][i])) return 0;
        t0 = chrono::steady_clock::now();
        turnNo++;
        lastTurn = turnNo >= N;
        bool first = turnNo == 1;
        for (int i = 0; i < N; i++) {
            bool nb = false;
            for (int _k = 0, j; _k < deg[i] && ((j = adj[i][_k]), true); _k++) nb |= U[1][j] > U[0][j];
            canA[1][i] = T[1][i] > 0 && (U[1][i] > 0 || nb);
        }
        vector<Plan> opp = genPlans(1, U[0], first ? 250.0 : 6.0);
        int pj = 0; double pv = -1e18;
        for (int j = 0; j < (int)opp.size(); j++) { double v = evaluate(opp[j].res, U[0]); if (v > pv) { pv = v; pj = j; } }
        int pred[MAXN]; memcpy(pred, opp[pj].res, sizeof pred);
        vector<Plan> mine = genPlans(0, pred, first ? 550.0 : 13.0);
        if (MIX > 0) { auto more = genPlans(0, U[1], first ? 750.0 : 22.0);  // plans against an idle opponent
                       mine.insert(mine.end(), more.begin(), more.end()); }
        int bi = 0; double bestScore = -1e18;
        for (int i = 0; i < (int)mine.size(); i++) {
            double mn = 1e18, sum = 0;
            for (auto& o : opp) { double v = evaluate(mine[i].res, o.res); mn = min(mn, v); sum += v; }
            double sc = ALPHA * mn + (1 - ALPHA) * sum / opp.size();
            sc = (1 - WPRED) * sc + WPRED * evaluate(mine[i].res, pred);
            if (mine[i].spread >= 0) sc += SPB;
            if (sc > bestScore) { bestScore = sc; bi = i; }
        }
        Plan& P = mine[bi];
        vector<int> picks = P.picks;
        if (picks.empty()) picks.push_back(0);
        while ((int)picks.size() < 5) picks.push_back(picks.back());
        int me = 0, them = 0, neu = 0, myHubs = 0, myReach = 0;
        for (int i = 0; i < N; i++) {
            int d = U[0][i] - U[1][i];
            if (d > 0) me++; else if (d < 0) them++; else neu++;
            if (U[0][i] >= 5) myHubs++;
            if (canA[0][i]) myReach++;
        }
        cerr << "t" << turnNo << " v=" << bestScore << " me=" << me << " them=" << them
             << " neu=" << neu << " reach=" << myReach << " hubs=" << myHubs
             << " plan=" << bi << "/" << mine.size() << "x" << opp.size()
             << " sp=" << P.spread << " ms=" << elapsed() << "\n";
        for (int i = 0; i < 5; i++) cout << picks[i] << "\n";
        if (P.spread >= 0) cout << P.spread << "\n"; else cout << "NONE\n";
        cout.flush();
    }
}
