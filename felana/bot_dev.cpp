// ODC Champions 2026 Qualifications — planets control bot
#pragma GCC optimize("O3")
#include <bits/stdc++.h>
using namespace std;

// ================= Engine =================
static const int MAXN = 96;
static int N, ADJS[MAXN + 1], ADJ[512], DEG[MAXN];
struct St { int16_t u[2][MAXN]; int16_t t[2][MAXN]; int turn; };
struct Mv { int8_t a[5]; int8_t sp; };

static void setGraph(int n, const vector<pair<int,int>>& es) {
    N = n; vector<vector<int>> l(n);
    for (auto& e : es) { l[e.first].push_back(e.second); l[e.second].push_back(e.first); }
    int c = 0; for (int i = 0; i < n; i++) { ADJS[i] = c; DEG[i] = l[i].size(); for (int j : l[i]) ADJ[c++] = j; } ADJS[n] = c;
}
static inline int ownOf(const St& s, int i) { int a = s.u[0][i], b = s.u[1][i]; return a > b ? 0 : (b > a ? 1 : -1); }
static inline void ownArr(const St& s, int8_t* o) { for (int i = 0; i < N; i++) o[i] = ownOf(s, i); }
static inline void canArr(const St& s, int p, const int8_t* own, uint8_t* out) {
    for (int i = 0; i < N; i++) {
        uint8_t ok = 0;
        if (s.t[p][i] > 0) {
            if (s.u[p][i] > 0) ok = 1;
            else for (int k = ADJS[i]; k < ADJS[i + 1]; k++) if (own[ADJ[k]] == p) { ok = 1; break; }
        }
        out[i] = ok;
    }
}
static St initState(int s0, int s1) {
    St s; memset(&s, 0, sizeof s);
    for (int i = 0; i < N; i++) s.t[0][i] = s.t[1][i] = 5;
    s.u[0][s0] = 5; s.t[0][s0] = 4; s.u[1][s1] = 5; s.t[1][s1] = 4; return s;
}
static void step(St& s, const Mv* m0, const Mv* m1) {
    int8_t own[MAXN]; uint8_t can[2][MAXN];
    ownArr(s, own); canArr(s, 0, own, can[0]); canArr(s, 1, own, can[1]);
    const Mv* ms[2] = {m0, m1};
    for (int p = 0; p < 2; p++) {
        const Mv* m = ms[p]; if (!m) continue;
        for (int k = 0; k < 5; k++) {
            int i = m->a[k]; if (i < 0 || i >= N || !can[p][i]) continue;
            s.u[p][i]++;
            bool dup = false; for (int j = 0; j < k; j++) if (m->a[j] == i) { dup = true; break; }
            if (!dup) s.t[p][i]--;
        }
    }
    for (int p = 0; p < 2; p++) {
        const Mv* m = ms[p]; if (!m) continue; int sp = m->sp;
        if (sp >= 0 && sp < N && s.u[p][sp] >= 5) { s.u[p][sp] -= 5; for (int k = ADJS[sp]; k < ADJS[sp + 1]; k++) s.u[p][ADJ[k]]++; }
    }
    ownArr(s, own);
    uint8_t d0[MAXN], d1[MAXN];
    for (int i = 0; i < N; i++) {
        int c0 = 0, c1 = 0;
        for (int k = ADJS[i]; k < ADJS[i + 1]; k++) { int o = own[ADJ[k]]; c0 += (o == 0); c1 += (o == 1); }
        d0[i] = (c1 > c0 && s.u[0][i] > 0); d1[i] = (c0 > c1 && s.u[1][i] > 0);
    }
    for (int i = 0; i < N; i++) { s.u[0][i] -= d0[i]; s.u[1][i] -= d1[i]; }
    s.turn++;
}
// 0 not over, 1 p0 wins, 2 p1 wins, 3 draw
static int result(const St& s, int& c0, int& c1) {
    c0 = c1 = 0; int n0 = 0, n1 = 0;
    for (int i = 0; i < N; i++) { int o = ownOf(s, i); c0 += o == 0; c1 += o == 1; n0 += s.u[0][i]; n1 += s.u[1][i]; }
    if (n0 == 0 && n1 == 0) return 3;
    if (n0 == 0) return 2;
    if (n1 == 0) return 1;
    if (c0 == N) return 1;
    if (c1 == N) return 2;
    if (s.turn >= N) return c0 > c1 ? 1 : (c1 > c0 ? 2 : 3);
    return 0;
}

// ================= AI =================
struct Params {
    double wCtrl = 10, wDeg = 0.6, wUnit = 0.35, wThreat = 2.0, wAtk = 1.0, wReach = 0.4;
    double wFront = 0.0;   // bonus for owned planets whose neighbours are mostly mine (erosion safety)
    double oppFrac = 0.35; // share of budget to predict the opponent
    int iters = 2500;      // arena budget (0 = time based)
    int depth = 1;         // 1 = eval after my move; 2 = + one greedy turn each
    int robust = 0;        // K: evaluate my top-K candidates against opponent top-K replies
    int mdepth = 1;        // depth used inside the matrix (2 = one more greedy turn)
    double wEro = 0;       // expected erosion losses (units on planets where enemy controls more neighbours)
    double wCap = 0;       // future assignment capacity (sum reachable tolerance, capped by turns left)
    int rollHC = 0;        // same, inside the hill climb (costly)
    int deep = 0;          // 2-turn lookahead: level-2 maximin over top-L stack moves of each side
    int L2 = 3;
    int open = 0;          // use single-agent beam search while turn < open (and fronts apart)
    int gapO = 3;          // min distance between armies for the beam
    int bD = 3, bW = 8;    // beam depth / width
    double wPl = 0;        // extra weight per planet inside the beam leaf eval
    int roll = 0;          // extra turns simulated with the cheap policy for both sides
    int pas = 0;           // passive (no-move) steps simulated after the move, to see erosion
    double aMin = 0.5;     // matrix aggregation: (1-aMin)*mean + aMin*min
};
static const char* PARAMS = "";
static void parseParams(Params& P, const string& s) {
    stringstream ss(s); string kv;
    while (getline(ss, kv, ',')) {
        auto p = kv.find('='); if (p == string::npos) continue;
        string k = kv.substr(0, p); double v = atof(kv.substr(p + 1).c_str());
        if (k == "wCtrl") P.wCtrl = v; else if (k == "wDeg") P.wDeg = v; else if (k == "wUnit") P.wUnit = v;
        else if (k == "wThreat") P.wThreat = v; else if (k == "wAtk") P.wAtk = v; else if (k == "wReach") P.wReach = v;
        else if (k == "wFront") P.wFront = v; else if (k == "oppFrac") P.oppFrac = v; else if (k == "iters") P.iters = (int)v;
        else if (k == "depth") P.depth = (int)v; else if (k == "robust") P.robust = (int)v;
        else if (k == "mdepth") P.mdepth = (int)v; else if (k == "pas") P.pas = (int)v; else if (k == "roll") P.roll = (int)v; else if (k == "open") P.open = (int)v; else if (k == "bD") P.bD = (int)v; else if (k == "gapO") P.gapO = (int)v; else if (k == "bW") P.bW = (int)v; else if (k == "wPl") P.wPl = v; else if (k == "deep") P.deep = (int)v; else if (k == "L2") P.L2 = (int)v; else if (k == "rollHC") P.rollHC = (int)v; else if (k == "wCap") P.wCap = v; else if (k == "wEro") P.wEro = v; else if (k == "aMin") P.aMin = v;
        else fprintf(stderr, "unknown param %s\n", k.c_str());
    }
}

static double evaluate(const St& s, int p, const Params& P) {
    int q = 1 - p; int8_t own[MAXN]; ownArr(s, own);
    int left = N - s.turn, cp = 0, cq = 0, np = 0, nq = 0;
    for (int i = 0; i < N; i++) { cp += own[i] == p; cq += own[i] == q; np += s.u[p][i]; nq += s.u[q][i]; }
    if (np == 0) return -1e7;
    if (nq == 0) return 1e7;
    if (left <= 0 || cp == N || cq == N) return (cp - cq) * 1000.0 + (cp > cq ? 1e6 : (cp < cq ? -1e6 : 0));
    double v = 0; int capP = 0, capQ = 0;
    for (int i = 0; i < N; i++) {
        int o = own[i]; int nbP = 0, nbQ = 0;
        for (int k = ADJS[i]; k < ADJS[i + 1]; k++) { int oo = own[ADJ[k]]; nbP += oo == p; nbQ += oo == q; }
        bool reachQ = s.t[q][i] > 0 && (s.u[q][i] > 0 || nbQ);
        bool reachP = s.t[p][i] > 0 && (s.u[p][i] > 0 || nbP);
        if (o == p) {
            v += P.wDeg * DEG[i] / 4.0;
            int m = s.u[p][i] - s.u[q][i];
            if (reachQ && m <= 5) v -= P.wThreat * (6 - m) / 6.0;
            if (nbQ > nbP) v -= P.wFront;
        } else if (o == q) {
            v -= P.wDeg * DEG[i] / 4.0;
            int m = s.u[q][i] - s.u[p][i];
            if (reachP && m <= 5) v += P.wAtk * (6 - m) / 6.0;
            if (nbP > nbQ) v += P.wFront;
        }
        if (nbQ > nbP && s.u[p][i] > 0) v -= P.wEro * min<int>(s.u[p][i], left);
        if (nbP > nbQ && s.u[q][i] > 0) v += P.wEro * min<int>(s.u[q][i], left);
        if (reachP) capP += s.t[p][i];
        if (reachQ) capQ += s.t[q][i];
        if (reachP) v += P.wReach * min<int>(s.t[p][i], left) / 5.0;
        if (reachQ) v -= P.wReach * min<int>(s.t[q][i], left) / 5.0;
    }
    v += P.wCap * (min(capP, left) - min(capQ, left));
    return (cp - cq) * P.wCtrl + v + P.wUnit * (np - nq);
}

static uint32_t rngs = 2463534242u;
static inline uint32_t rnd(uint32_t n) { rngs ^= rngs << 13; rngs ^= rngs >> 17; rngs ^= rngs << 5; return rngs % n; }
static inline double nowMs() { return chrono::duration<double, milli>(chrono::steady_clock::now().time_since_epoch()).count(); }

static Mv PASS() { Mv m; for (int k = 0; k < 5; k++) m.a[k] = -1; m.sp = -1; return m; }

// cheap greedy policy for lookahead: best "stack 5 on one planet" with optional spread there
static Mv fastPolicy(const St& s, int p, const Params& P);
static Mv cheapPolicy(const St& s, int p);

static double valueOf(const St& s, int p, const Mv& m, const Mv* om, const Params& P) {
    St c = s;
    if (p == 0) step(c, &m, om); else step(c, om, &m);
    if (P.depth >= 2 && c.turn < N) {
        Mv a = fastPolicy(c, 0, P), b = fastPolicy(c, 1, P);
        step(c, &a, &b);
    }
    for (int k = 0; k < P.roll && c.turn < N - 1; k++) { Mv a = cheapPolicy(c, 0), b = cheapPolicy(c, 1); step(c, &a, &b); }
    for (int k = 0; k < P.pas && c.turn < N - 1; k++) step(c, nullptr, nullptr);
    return evaluate(c, p, P);
}

static Mv fastPolicy(const St& s, int p, const Params& P) {
    int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, p, own, can);
    Mv best = PASS(); double bv = -1e18;
    Params Q = P; Q.depth = 1;
    for (int i = 0; i < N; i++) {
        if (!can[i]) continue;
        for (int sp = -1; sp <= 0; sp++) {
            Mv m; for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = sp < 0 ? -1 : i;
            St c = s; if (p == 0) step(c, &m, nullptr); else step(c, nullptr, &m);
            double v = evaluate(c, p, Q); if (v > bv) { bv = v; best = m; }
        }
    }
    return best;
}


// cheap O(E) policy: best "5 units on i" with optional spread from i
static Mv cheapPolicy(const St& s, int p) {
    int q = 1 - p; int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, p, own, can);
    Mv best = PASS(); double bv = -1e9;
    for (int i = 0; i < N; i++) {
        if (!can[i]) continue;
        int mu = s.u[p][i], ou = s.u[q][i];
        // stack only
        double vs = 0; int o = own[i];
        if (mu + 5 > ou) vs += (o == p) ? 0 : (o == q ? 2.0 : 1.0);
        else if (mu + 5 == ou && o == q) vs += 1.0;
        if (o == p && mu - ou <= 5) { for (int k = ADJS[i]; k < ADJS[i + 1]; k++) if (own[ADJ[k]] == q) { vs += 0.6 * (6 - (mu - ou)) / 6.0; break; } }
        vs += 0.02 * DEG[i];
        // stack + spread
        double vp = 0; int left = mu + 5 - 5;
        int oi = left > ou ? p : (ou > left ? q : -1);
        vp += (oi == p ? 0 : 0) - (o == p && oi != p ? 1.0 : 0) + (o != p && oi == p ? 1.0 : 0) + (o == q && oi == -1 ? 1.0 : 0);
        for (int k = ADJS[i]; k < ADJS[i + 1]; k++) {
            int j = ADJ[k]; int a = s.u[p][j], b = s.u[q][j]; int oj = own[j];
            int nj = a + 1 > b ? p : (b > a + 1 ? q : -1);
            if (oj != p && nj == p) vp += (oj == q ? 2.0 : 1.0);
            else if (oj == q && nj == -1) vp += 1.0;
            vp += 0.05;
        }
        if (vs > bv) { bv = vs; for (int k = 0; k < 5; k++) best.a[k] = i; best.sp = -1; }
        if (vp > bv) { bv = vp; for (int k = 0; k < 5; k++) best.a[k] = i; best.sp = i; }
    }
    return best;
}
struct SearchRes { Mv m; double v; };
struct Cand { Mv m; double v; };
static Mv normMv(Mv m) { sort(m.a, m.a + 5); return m; }
static bool sameMv(const Mv& a, const Mv& b) { return memcmp(&a, &b, sizeof(Mv)) == 0; }
static vector<Cand>* TOP = nullptr; static int TOPK = 0;
static void pushTop(const Mv& m0, double v) {
    if (!TOP) return; Mv m = normMv(m0);
    for (auto& c : *TOP) if (sameMv(c.m, m)) { if (v > c.v) c.v = v; return; }
    if ((int)TOP->size() < TOPK) { TOP->push_back({m, v}); return; }
    int wi = 0; for (int i = 1; i < (int)TOP->size(); i++) if ((*TOP)[i].v < (*TOP)[wi].v) wi = i;
    if (v > (*TOP)[wi].v) (*TOP)[wi] = {m, v};
}
static SearchRes search(const St& s, int p, const Mv* om, const Params& P, long iters, double deadline) {
    int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, p, own, can);
    vector<int> cands, spr;
    for (int i = 0; i < N; i++) { if (can[i]) cands.push_back(i); if (can[i] || s.u[p][i] > 0) spr.push_back(i); }
    Mv best = PASS(); double bv = valueOf(s, p, best, om, P); long used = 1;
    Mv m;
    auto tryM = [&]() { double v = valueOf(s, p, m, om, P); used++; pushTop(m, v); if (v >= bv) { bv = v; best = m; return true; } return false; };
    for (int i : spr) { m = PASS(); m.sp = i; tryM(); }
    int bsp = best.sp;
    for (int i : cands) { for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = -1; tryM(); m.sp = i; tryM(); m.sp = bsp; tryM(); }
    if (cands.empty() && spr.empty()) return {best, bv};
    if (!cands.empty()) {
        m = best;
        for (int k = 0; k < 5; k++) {
            int bi = m.a[k]; double bvv = -1e18;
            for (int i : cands) { m.a[k] = i; double v = valueOf(s, p, m, om, P); used++; pushTop(m, v); if (v > bvv) { bvv = v; bi = i; } }
            m.a[k] = bi;
        }
        tryM();
    }
    while (used < iters) {
        if (deadline > 0 && (used & 15) == 0 && nowMs() > deadline) break;
        m = best; int r = rnd(10);
        if (!cands.empty() && r < 5) m.a[rnd(5)] = cands[rnd(cands.size())];
        else if (!cands.empty() && r < 7) { int i = cands[rnd(cands.size())]; int k = 1 + rnd(4); for (int j = 0; j < k; j++) m.a[rnd(5)] = i; }
        else if (r < 9 || cands.empty()) m.sp = rnd(4) == 0 ? -1 : spr[rnd(spr.size())];
        else { m.a[rnd(5)] = cands[rnd(cands.size())]; m.sp = rnd(3) == 0 ? -1 : spr[rnd(spr.size())]; }
        tryM();
    }
    return {best, bv};
}


// level-2 value of state c for player p: maximin over the top-L "stack" moves of each side
static void topStack(const St& c, int p, const Params& P, int L, vector<Cand>& out) {
    int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(c, own); canArr(c, p, own, can);
    out.clear();
    for (int i = 0; i < N; i++) {
        if (!can[i]) continue;
        for (int sp = 0; sp < 2; sp++) {
            Mv m; for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = sp ? i : -1;
            St d = c; if (p == 0) step(d, &m, nullptr); else step(d, nullptr, &m);
            double v = evaluate(d, p, P);
            if ((int)out.size() < L) out.push_back({m, v});
            else { int wi = 0; for (int k = 1; k < L; k++) if (out[k].v < out[wi].v) wi = k; if (v > out[wi].v) out[wi] = {m, v}; }
        }
    }
    if (out.empty()) out.push_back({PASS(), 0});
}
static double level2(const St& c, int p, const Params& P) {
    if (c.turn >= N) return evaluate(c, p, P);
    vector<Cand> mine, theirs; topStack(c, p, P, P.L2, mine); topStack(c, 1 - p, P, P.L2, theirs);
    double best = -1e18;
    for (auto& a : mine) {
        double mn = 1e18;
        for (auto& b : theirs) {
            St d = c; if (p == 0) step(d, &a.m, &b.m); else step(d, &b.m, &a.m);
            for (int k = 0; k < P.pas && d.turn < N - 1; k++) step(d, nullptr, nullptr);
            mn = min(mn, evaluate(d, p, P));
        }
        best = max(best, mn);
    }
    return best;
}
static double cellValue(const St& s, int p, const Mv& my, const Mv& op, const Params& P) {
    St c = s;
    if (p == 0) step(c, &my, &op); else step(c, &op, &my);
    if (P.deep) return level2(c, p, P);
    if (P.mdepth >= 2 && c.turn < N) { Mv a = fastPolicy(c, 0, P), b = fastPolicy(c, 1, P); step(c, &a, &b); }
    for (int k = 0; k < P.roll && c.turn < N - 1; k++) { Mv a = cheapPolicy(c, 0), b = cheapPolicy(c, 1); step(c, &a, &b); }
    for (int k = 0; k < P.pas && c.turn < N - 1; k++) step(c, nullptr, nullptr);
    return evaluate(c, p, P);
}
static Mv decideRobust(const St& s, int p, const Params& P, double ms) {
    int K = P.robust; double t0 = nowMs();
    long it = P.iters; bool timed = ms > 0;
    auto dl = [&](double f) { return timed ? t0 + ms * f : 0.0; };
    auto lim = [&](double f) { return timed ? LONG_MAX : (long)(it * f); };
    vector<Cand> oppTop, myTop;
    TOPK = K; TOP = &oppTop; SearchRes ro = search(s, 1 - p, nullptr, P, lim(0.3), dl(0.3));
    TOP = &myTop; search(s, p, nullptr, P, lim(0.3), dl(0.6));
    TOPK = 2 * K; search(s, p, &ro.m, P, lim(0.25), dl(0.85));
    TOP = nullptr;
    sort(oppTop.begin(), oppTop.end(), [](const Cand& a, const Cand& b) { return a.v > b.v; });
    sort(myTop.begin(), myTop.end(), [](const Cand& a, const Cand& b) { return a.v > b.v; });
    Mv best = myTop.empty() ? PASS() : myTop[0].m; double bv = -1e18;
    for (auto& mc : myTop) {
        double sum = 0, mn = 1e18; int cnt = 0;
        for (auto& oc : oppTop) { double v = cellValue(s, p, mc.m, oc.m, P); sum += v; mn = min(mn, v); cnt++; }
        if (!cnt) break;
        double agg = (1 - P.aMin) * sum / cnt + P.aMin * mn;
        if (agg > bv) { bv = agg; best = mc.m; }
        if (timed && nowMs() > t0 + ms) break;
    }
    return best;
}

// ---- single-agent beam search (opponent passive) for the opening ----
static void genMoves(const St& s, int p, vector<Mv>& out) {
    int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, p, own, can);
    out.clear(); int q = 1 - p;
    vector<int> neu;
    for (int i = 0; i < N; i++) {
        if (!can[i]) continue;
        Mv m; for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = -1; out.push_back(m); m.sp = i; out.push_back(m);
        if (own[i] != p && s.u[p][i] + 1 > s.u[q][i]) neu.push_back(i);
    }
    // spread from an existing stack + stack elsewhere
    for (int j = 0; j < N; j++) if (s.u[p][j] >= 5) {
        Mv m; m.sp = j; for (int k = 0; k < 5; k++) m.a[k] = j; out.push_back(m);
        for (int i : neu) { for (int k = 0; k < 5; k++) m.a[k] = i; out.push_back(m); }
    }
    // 1 unit on up to 5 capturable planets (by degree), with/without spread from biggest stack
    if (!neu.empty()) {
        sort(neu.begin(), neu.end(), [](int a, int b) { return DEG[a] > DEG[b]; });
        Mv m; for (int k = 0; k < 5; k++) m.a[k] = neu[min<int>(k, neu.size() - 1)]; m.sp = -1; out.push_back(m);
        int bj = -1; for (int j = 0; j < N; j++) if (s.u[p][j] >= 5 && (bj < 0 || DEG[j] > DEG[bj])) bj = j;
        if (bj >= 0) { m.sp = bj; out.push_back(m); }
    }
}
static double leafEval(const St& s, int p, const Params& P) {
    double v = evaluate(s, p, P);
    if (P.wPl) { int c = 0; for (int i = 0; i < N; i++) c += ownOf(s, i) == p; v += P.wPl * c; }
    return v;
}
static Mv planSearch(const St& s0, int p, const Params& P, double deadline) {
    struct Node { St s; Mv first; double v; };
    vector<Node> beam = {{s0, PASS(), 0}}; vector<Mv> moves;
    Mv bestFirst = PASS(); double bestV = -1e18;
    for (int d = 0; d < P.bD; d++) {
        vector<Node> next;
        for (auto& nd : beam) {
            if (nd.s.turn >= N) continue;
            genMoves(nd.s, p, moves);
            for (auto& m : moves) {
                Node c{nd.s, d == 0 ? m : nd.first, 0};
                if (p == 0) step(c.s, &m, nullptr); else step(c.s, nullptr, &m);
                c.v = leafEval(c.s, p, P); next.push_back(c);
            }
            if (deadline > 0 && nowMs() > deadline) break;
        }
        if (next.empty()) break;
        sort(next.begin(), next.end(), [](const Node& a, const Node& b) { return a.v > b.v; });
        if ((int)next.size() > P.bW) next.resize(P.bW);
        bestFirst = next[0].first; bestV = next[0].v;
        beam.swap(next);
        if (deadline > 0 && nowMs() > deadline) break;
    }
    return bestFirst;
}
static bool farApart(const St& s, int gap) {
    // BFS distance between any planet with my units and any with opp units
    int dist[MAXN]; for (int i = 0; i < N; i++) dist[i] = -1;
    vector<int> q; for (int i = 0; i < N; i++) if (s.u[0][i] > 0) { dist[i] = 0; q.push_back(i); }
    for (size_t h = 0; h < q.size(); h++) { int x = q[h]; if (s.u[1][x] > 0) return dist[x] > gap; if (dist[x] >= gap + 1) continue;
        for (int k = ADJS[x]; k < ADJS[x + 1]; k++) { int y = ADJ[k]; if (dist[y] < 0) { dist[y] = dist[x] + 1; q.push_back(y); } } }
    return true;
}
static Mv decide(const St& s, int p, const Params& P, double ms) {
    if (P.open > 0 && s.turn < P.open && (P.gapO < 0 || farApart(s, P.gapO))) { if (getenv("DBGOPEN")) fprintf(stderr, "beam t%d\n", s.turn); return planSearch(s, p, P, ms > 0 ? nowMs() + ms : 0); }
    if (P.robust > 0) return decideRobust(s, p, P, ms);
    if (ms > 0) {
        double t0 = nowMs();
        Mv opp = search(s, 1 - p, nullptr, P, LONG_MAX, t0 + ms * P.oppFrac).m;
        return search(s, p, &opp, P, LONG_MAX, t0 + ms).m;
    }
    long oi = (long)(P.iters * P.oppFrac);
    Mv opp = search(s, 1 - p, nullptr, P, oi, 0).m;
    return search(s, p, &opp, P, P.iters - oi, 0).m;
}

#ifdef ARENA
// ================= Arena =================
struct Map { int n; vector<pair<int,int>> e; int s0, s1; };
static uint32_t mseed = 1;
static uint32_t mr(uint32_t n) { mseed = mseed * 1103515245u + 12345u; return (mseed >> 8) % n; }
static Map genMap() {
    Map M; int half = 8 + mr(38); M.n = half * 2; set<pair<int,int>> es;
    auto add = [&](int a, int b) {
        if (a == b || (int)M.e.size() >= 198) return;
        auto k = make_pair(min(a, b), max(a, b)); if (es.count(k)) return; es.insert(k); M.e.push_back(k);
        int a2 = a ^ 1, b2 = b ^ 1; auto k2 = make_pair(min(a2, b2), max(a2, b2)); if (!es.count(k2)) { es.insert(k2); M.e.push_back(k2); }
    };
    for (int i = 2; i < M.n; i++) add(i, mr(i));
    add(0, 2 + mr(M.n - 2));
    int extra = M.n * (30 + mr(60)) / 100;
    for (int k = 0; k < extra; k++) add(mr(M.n), mr(M.n));
    M.s0 = 2 * mr(half); M.s1 = M.s0 ^ 1; return M;
}
static vector<Map> loadMaps() {
    vector<Map> r; ifstream f("maps.txt"); string line;
    while (getline(f, line)) { stringstream ss(line); Map M; int e; if (!(ss >> M.n >> e >> M.s0 >> M.s1)) continue;
        for (int i = 0; i < e; i++) { int a, b; ss >> a >> b; M.e.push_back({a, b}); } r.push_back(M); }
    return r;
}
static int play(const Map& M, const Params& A, const Params& B, int& c0, int& c1) {
    setGraph(M.n, M.e); St s = initState(M.s0, M.s1);
    while (true) {
        int r = result(s, c0, c1); if (r) return r;
        Mv a = decide(s, 0, A, 0), b = decide(s, 1, B, 0);
        step(s, &a, &b);
    }
}
int main(int argc, char** argv) {
    Params A, B; if (argc > 1) parseParams(A, argv[1]); if (argc > 2) parseParams(B, argv[2]);
    if (getenv("SOLO")) {
        int T = atoi(getenv("SOLO")); auto maps = loadMaps(); double sp = 0, su = 0; int k = 0;
        for (auto& M : maps) { setGraph(M.n, M.e); St s = initState(M.s0, M.s1); Mv pass = PASS();
            for (int t = 0; t < T; t++) { Mv a = decide(s, 0, A, 0); step(s, &a, &pass); }
            int c0 = 0, u0 = 0; for (int i = 0; i < N; i++) { c0 += ownOf(s, i) == 0; u0 += s.u[0][i]; } sp += c0; su += u0; k++; }
        printf("solo T=%d: planets %.2f units %.2f (maps %d)\n", T, sp / k, su / k, k); return 0;
    }
    int games = argc > 3 ? atoi(argv[3]) : 20; mseed = argc > 4 ? atoi(argv[4]) : 7;
    auto maps = loadMaps(); int w = 0, l = 0, d = 0; long diff = 0; double t0 = nowMs();
    for (int g = 0; g < games; g++) {
        Map M = g < (int)maps.size() ? maps[g] : genMap();
        for (int sw = 0; sw < 2; sw++) {
            int c0, c1; int r = sw ? play(M, B, A, c0, c1) : play(M, A, B, c0, c1);
            int ca = sw ? c1 : c0, cb = sw ? c0 : c1; diff += ca - cb;
            bool wa = sw ? r == 2 : r == 1, wb = sw ? r == 1 : r == 2;
            if (wa) w++; else if (wb) l++; else d++;
        }
    }
    printf("A W%d L%d D%d  %.1f%%  avgdiff %.2f  %.0fs\n", w, l, d, 100.0 * (w + d * 0.5) / (w + l + d), (double)diff / (w + l + d), (nowMs() - t0) / 1000);
}
#elif defined(TEACH)
// ================= Imitation tuning =================
struct Pos { int g; St s; Mv em, om; };
struct G { int n; vector<pair<int,int>> e; };
static vector<G> GS; static vector<Pos> PS;
static Mv rdMv(stringstream& ss) { Mv m; for (int k = 0; k < 5; k++) { int x; ss >> x; m.a[k] = x; } int sp; ss >> sp; m.sp = sp; return m; }
static double metric(const Params& P, double& top1) {
    double sum = 0; int cnt = 0, hit = 0; int curg = -1;
    for (auto& ps : PS) {
        if (ps.g != curg) { setGraph(GS[ps.g].n, GS[ps.g].e); curg = ps.g; }
        const St& s = ps.s; int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, 0, own, can);
        double ve = valueOf(s, 0, ps.em, &ps.om, P);
        int better = 0, tot = 0;
        for (int i = 0; i < N; i++) {
            if (!can[i]) continue;
            for (int sp = 0; sp < 2; sp++) {
                Mv m; for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = sp ? i : -1;
                double v = valueOf(s, 0, m, &ps.om, P); tot++; if (v > ve + 1e-9) better += 2; else if (v > ve - 1e-9) better += 1;
            }
        }
        if (!tot) continue;
        sum += (double)better / (2.0 * tot); cnt++; hit += better == 0;
    }
    top1 = (double)hit / max(cnt, 1);
    return sum / max(cnt, 1);
}
int main(int argc, char** argv) {
    Params P; if (argc > 1) parseParams(P, argv[1]);
    ifstream f("teach.txt"); string line;
    while (getline(f, line)) {
        stringstream ss(line); string tag; ss >> tag;
        if (tag == "G") { G g; int e; ss >> g.n >> e; for (int i = 0; i < e; i++) { int a, b; ss >> a >> b; g.e.push_back({a, b}); } GS.push_back(g); }
        else if (tag == "P") {
            Pos p; p.g = GS.size() - 1; memset(&p.s, 0, sizeof p.s); int n = GS.back().n; ss >> p.s.turn; N = n;
            for (int i = 0; i < n; i++) ss >> p.s.u[0][i]; for (int i = 0; i < n; i++) ss >> p.s.t[0][i];
            for (int i = 0; i < n; i++) ss >> p.s.u[1][i]; for (int i = 0; i < n; i++) ss >> p.s.t[1][i];
            p.em = rdMv(ss); p.om = rdMv(ss); PS.push_back(p);
        }
    }
    if (argc > 3 && string(argv[2]) == "dbg") {
        int gi = atoi(argv[3]), tmax = argc > 4 ? atoi(argv[4]) : 4;
        for (auto& ps : PS) {
            if (ps.g != gi || ps.s.turn > tmax) continue;
            setGraph(GS[gi].n, GS[gi].e); const St& s = ps.s; int8_t own[MAXN]; uint8_t can[MAXN]; ownArr(s, own); canArr(s, 0, own, can);
            vector<pair<double,string>> r;
            for (int i = 0; i < N; i++) if (can[i]) for (int sp = 0; sp < 2; sp++) { Mv m; for (int k = 0; k < 5; k++) m.a[k] = i; m.sp = sp ? i : -1;
                r.push_back({valueOf(s, 0, m, &ps.om, P), to_string(i) + (sp ? "+sp" : "") + "(d" + to_string(DEG[i]) + ",u" + to_string(s.u[0][i]) + ")"}); }
            sort(r.rbegin(), r.rend());
            string e; for (int k = 0; k < 5; k++) e += to_string(ps.em.a[k]) + " "; e += "sp " + to_string(ps.em.sp);
            printf("turn %d expert [%s] val %.2f | ", s.turn, e.c_str(), valueOf(s, 0, ps.em, &ps.om, P));
            for (int k = 0; k < min<int>(6, r.size()); k++) printf("%s=%.2f  ", r[k].second.c_str(), r[k].first); printf("\n");
        }
        return 0;
    }
    double t1; double m = metric(P, t1);
    printf("positions %zu  rankfrac %.4f top1 %.3f\n", PS.size(), m, t1); fflush(stdout);
    if (argc > 2 && string(argv[2]) == "tune") {
        vector<pair<string, double*>> ks = {{"wDeg", &P.wDeg}, {"wUnit", &P.wUnit}, {"wThreat", &P.wThreat}, {"wAtk", &P.wAtk}, {"wReach", &P.wReach}, {"wFront", &P.wFront}, {"wCap", &P.wCap}};
        for (int round = 0; round < 3; round++) {
            for (auto& kv : ks) {
                double orig = *kv.second; double bestv = orig;
                for (double c : {0.0, orig * 0.5, orig * 2, orig + 0.5, orig + 2, max(0.0, orig - 0.5)}) {
                    *kv.second = c; double tt; double mm = metric(P, tt);
                    if (mm < m - 1e-4) { m = mm; bestv = c; }
                }
                *kv.second = bestv;
                printf("round %d %s=%.3f  rankfrac %.4f\n", round, kv.first.c_str(), bestv, m); fflush(stdout);
            }
            for (int pv : {0, 1, 2, 3, 5}) { int o = P.pas; P.pas = pv; double tt; double mm = metric(P, tt); if (mm < m - 1e-4) m = mm; else P.pas = o; }
            printf("round %d pas=%d rankfrac %.4f\n", round, P.pas, m);
        }
        printf("FINAL wDeg=%.3f,wUnit=%.3f,wThreat=%.3f,wAtk=%.3f,wReach=%.3f,wFront=%.3f,wCap=%.3f,pas=%d\n", P.wDeg, P.wUnit, P.wThreat, P.wAtk, P.wReach, P.wFront, P.wCap, P.pas);
    }
}
#else
// ================= CodinGame IO =================
int main() {
    int n, e; cin >> n >> e; vector<pair<int,int>> es(e);
    for (auto& x : es) cin >> x.first >> x.second;
    setGraph(n, es);
#ifdef DUMP
    fprintf(stderr, "N %d %d\n", n, e); for (auto& x : es) fprintf(stderr, "E %d %d\n", x.first, x.second);
#endif
    { string em = "MAP " + to_string(n) + " " + to_string(e); for (auto& x : es) em += " " + to_string(x.first) + " " + to_string(x.second); fprintf(stderr, "%s\n", em.c_str()); }
    Params P; parseParams(P, PARAMS); St s; memset(&s, 0, sizeof s); int turn = 0;
    while (true) {
        for (int i = 0; i < n; i++) { int a, b, c, d, f; if (!(cin >> a >> b >> c >> d >> f)) return 0; s.u[0][i] = a; s.t[0][i] = b; s.u[1][i] = c; s.t[1][i] = d;
#ifdef DUMP
            fprintf(stderr, "I %d %d %d %d %d %d\n", i, a, b, c, d, f);
#endif
        }
        s.turn = turn;
        if (turn == 0) { int a0 = -1, a1 = -1; for (int i = 0; i < n; i++) { if (s.u[0][i]) a0 = i; if (s.u[1][i]) a1 = i; } fprintf(stderr, "START %d %d\n", a0, a1); }
        double t0 = nowMs();
        Mv m = decide(s, 0, P, turn == 0 ? 700 : 30);
        turn++;
        for (int k = 0; k < 5; k++) printf("%d\n", m.a[k] < 0 ? 0 : m.a[k]);
        if (m.sp >= 0) printf("%d\n", m.sp); else printf("NONE\n");
        fflush(stdout);
        fprintf(stderr, "t%d %.1fms\n", turn, nowMs() - t0);
    }
}
#endif
