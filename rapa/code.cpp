// ODC Champions 2026 Qualifications - planet control bot (v14: simultaneous-move matrix + unit margins, tuned)
// Each turn both sides generate candidate plans (placements + spread). Every pair
// (my plan, opponent plan) is simulated for one turn (placement, spread, attrition) and
// scored; I play the plan with the best mix of worst case and average over opponent plans.
#pragma GCC optimize("O3,unroll-loops")  // CodinGame compiles without optimisation by default
#include <bits/stdc++.h>
using namespace std;

const int MAXN = 96;
double VOR = 0.5;     // uncontrolled planet closer to one side (territory race)
double DEGW = 0.08;   // extra value of a controlled planet per neighbour
double TOL0 = 0.075, TOLK = 0.04;  // cost of using a planet's placement tolerance
double UNITW = 0.002; // value of each unit
double ALPHA = 1.0;   // weight of the worst case vs average over opponent plans
double NSRC = 13;     // spread sources tried per side
double NSTACK = 10;   // "stack 5" plans per side
double MIX = 0;       // also generate plans against an idle opponent
double WPRED = 0.25;   // extra weight of the predicted opponent plan in the score
double TIMEX = 0;     // >0 disables time limits (local testing only)
double MARG = 0.3, MCAP = 5; // value of each unit of margin on a controlled planet (capped)
double SPB = 0;       // bonus for plans that spread
double STACKSRC = 0;  // also try spreading from my largest existing stacks (>= 5 units)
static void env(const char* k, double& v) { if (const char* e = getenv(k)) v = atof(e); }

int N, E;
int adj[MAXN][MAXN], deg[MAXN];   // adjacency as plain arrays (fast even without inlining)
int U[2][MAXN], T[2][MAXN], canA[2][MAXN];
int turnNo = 0;
bool lastTurn = false;
chrono::steady_clock::time_point t0;
static inline double elapsed() { if (TIMEX > 1) return 0; return chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count(); }
static inline int ctrl(int m, int o) { return m > o ? 1 : (o > m ? -1 : 0); }

// Score for side `me` with units m vs opponent units o after both moves:
// apply end-of-turn attrition, then value control and territory.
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
    for (int i = 0; i < N; i++) {
        if (c2[i]) s += c2[i] * (1.0 + DEGW * deg[i] + MARG * min<double>(abs(m2[i] - o2[i]) - 1, MCAP));
        else if (dm[i] < dop[i]) s += VOR; else if (dop[i] < dm[i]) s -= VOR;
    }
    return s + UNITW * (tm - to);
}

struct Plan { vector<int> picks; int spread = -1; int res[MAXN]; };

// Apply a plan of side `me` to its units: placements then spread.
static void applyPlan(int me, Plan& p) {
    for (int i = 0; i < N; i++) p.res[i] = U[me][i];
    for (int x : p.picks) p.res[x]++;
    if (p.spread >= 0) { p.res[p.spread] -= 5; for (int _k = 0, j; _k < deg[p.spread] && ((j = adj[p.spread][_k]), true); _k++) p.res[j]++; }
}

// Greedy plan for side `me` against opponent units `o`, with optional forced spread source s
// and optional forced stack target st (5 units).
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
            if ((p & 7) == 0 && elapsed() > hardStop) break;  // never risk the 50 ms limit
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

// Candidate plans for side `me`.
static vector<Plan> genPlans(int me, const int* vs, double hardStop) {
    int op = 1 - me;
    vector<Plan> plans;
    plans.push_back(greedy(me, vs, -1, -1, hardStop));
    // spread sources ranked by neighbours a spread would win
    vector<pair<double,int>> cand, stk;
    for (int p = 0; p < N; p++) {
        if (canA[me][p] || U[me][p] >= 5) {
            double pot = 0;
            for (int _k = 0, j; _k < deg[p] && ((j = adj[p][_k]), true); _k++) pot += (U[me][j] <= U[op][j] && U[me][j] + 1 > U[op][j]) ? 1.0 : (U[me][j] > U[op][j] ? 0.2 : 0.0);
            if (U[me][p] >= 5 || canA[me][p]) cand.push_back({pot, p});
        }
        if (canA[me][p]) {
            // contested planets: the opponent has units there or can reach it
            bool contested = U[op][p] > 0 || canA[op][p];
            if (contested) stk.push_back({(double)deg[p] + U[op][p], p});
        }
    }
    sort(cand.rbegin(), cand.rend());
    for (int i = 0; i < (int)cand.size() && i < (int)NSRC; i++) {
        if (elapsed() > hardStop) break;
        plans.push_back(greedy(me, vs, cand[i].second, -1, hardStop));
    }
    if (STACKSRC > 0) {   // existing stacks: a spread from them costs no placement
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
    env("ALPHA",ALPHA); env("NSRC",NSRC); env("NSTACK",NSTACK); env("NOTIME",TIMEX); env("MIX",MIX); env("WPRED",WPRED); env("MARG",MARG); env("MCAP",MCAP); env("SPB",SPB); env("STACKSRC",STACKSRC); if (TIMEX > 0.5) TIMEX = 2;
    cin >> N >> E;
    for (int i = 0; i < E; i++) { int a, b; cin >> a >> b; adj[a][deg[a]++] = b; adj[b][deg[b]++] = a; }
    while (true) {
        for (int i = 0; i < N; i++)
            if (!(cin >> U[0][i] >> T[0][i] >> U[1][i] >> T[1][i] >> canA[0][i])) return 0;
        t0 = chrono::steady_clock::now();
        turnNo++;
        lastTurn = turnNo >= N;
        bool first = turnNo == 1;
        for (int i = 0; i < N; i++) {   // opponent's reachable planets
            bool nb = false;
            for (int _k = 0, j; _k < deg[i] && ((j = adj[i][_k]), true); _k++) nb |= U[1][j] > U[0][j];
            canA[1][i] = T[1][i] > 0 && (U[1][i] > 0 || nb);
        }
        vector<Plan> opp = genPlans(1, U[0], first ? 250.0 : 6.0);
        // the opponent's preferred plan (their view, against my idle units) = prediction
        int pj = 0; double pv = -1e18;
        for (int j = 0; j < (int)opp.size(); j++) { double v = evaluate(opp[j].res, U[0]); if (v > pv) { pv = v; pj = j; } }
        int pred[MAXN]; memcpy(pred, opp[pj].res, sizeof pred);
        vector<Plan> mine = genPlans(0, pred, first ? 550.0 : 13.0);       // plans against the prediction
        if (MIX > 0) { auto more = genPlans(0, U[1], first ? 750.0 : 22.0);  // plans against an idle opponent
                       mine.insert(mine.end(), more.begin(), more.end()); }
        // also: my greedy best response to each of the opponent's top plans
        // payoff matrix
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
        cerr << "t" << turnNo << " v=" << bestScore << " plan=" << bi << "/" << mine.size() << "x" << opp.size() << " sp=" << P.spread << " ms=" << elapsed() << "\n";
        for (int i = 0; i < 5; i++) cout << picks[i] << "\n";
        if (P.spread >= 0) cout << P.spread << "\n"; else cout << "NONE\n";
        cout.flush();
    }
}
