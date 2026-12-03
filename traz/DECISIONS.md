# Traz Bot — Strategy Decisions

**Rule**: Traz requires explicit approval for each ranked submission. Present test results first.
**Rule**: No Git pushes without explicit instruction.

---

## ★ ADOPTED BOT — "v16" (simultaneous-move matrix + attrition settling)

`traz/bot.cpp` **is now v16** — Traz's best bot. Verified stronger *and* timing-safe vs the beam
and vNext versions (see comparison below). This is the base we improve from.

### Validation (2026-12-03, same opponents for all bots)

| Bot | rank1 | rank2 | rank5 | rank10 | default | max turn time | verdict |
|-----|-------|-------|-------|--------|---------|---------------|---------|
| **v16** | L 18-21 | L 16-17 | L 11-29 | **W 23-15** | **W 18-3** | **~20 ms ✓** | **adopted** |
| vNext | L 24-57 | — | — | — | W 46-0 | 63–93 ms ✗ | rejected (timeout risk) |

Losses to ranks 1–2 are within 1–3 planets — v16 is competitive at the top and only uses ~20 ms of
the 50 ms budget, leaving headroom to push.

### Architecture — simultaneous-move payoff matrix
Unlike the beam bot (which samples a few opponent replies), v16 treats each turn as a **simultaneous
game**:
1. Generate candidate **Plans** for *both* sides (`genPlans`).
2. Predict the opponent: their best plan vs our idle units → `pred`.
3. Generate our plans against `pred`.
4. Build the **payoff matrix** `my_plans × opp_plans`; each cell is a 1-turn `evaluate`.
5. Pick our plan maximizing `ALPHA·worstCase + (1−ALPHA)·average` over opp plans, blended with
   `WPRED` weight on the score vs the predicted plan. `ALPHA=1.0` ⇒ essentially **minimax** (worst
   case), softened by the `WPRED=0.25` prediction term.

### `evaluate(m, o)` — the heart
- **Attrition model**: a planet loses 1 unit when more neighbours are enemy-controlled than yours
  (`theirs > mine`). Models combat erosion directly.
- **Attrition settling (`SETTLE=3`)**: after the move, simulate up to 3 *attrition-only* steps —
  projecting how the board will *erode over future turns* with no new units. A position is only good
  if it's **stable**, not just good this instant. This is v16's key edge: it sees overextension
  collapse before committing.
- **Elimination**: total-units 0 ⇒ ±1e6.
- **Voronoi territory race (`VOR=0.5`)**: BFS distance from my-controlled vs enemy-controlled
  planets; neutral planets credit whoever is closer. Rewards positioning to claim open ground.
- **Control value**: `±(1 + DEGW·deg + MARG·min(|margin|−1, MCAP))` — a held planet is worth 1, plus
  connectivity, plus a capped bonus for a comfortable unit margin (defensible lead, not overkill).
- `UNITW·(totalMine − totalTheirs)` tiebreaker.
- `ATTW` (attrition-exposure penalty) and `SPB`/`STACKSRC` are **disabled by default** — tuning knobs.

### `greedy()` — plan builder
Greedily places the 5 units by best **value-gain-per-unit rate**, minus a **tolerance cost**
(`TOL0 + TOLK·(5−T)`) that discourages burning a planet's placement tolerance. Can be forced to use
a spread source or a 5-stack target. Fully time-bounded (`hardStop`).

### `genPlans()` — candidate set
Base greedy + spread-source plans (top `NSRC=13`, ranked by neighbours a spread would flip) + stack
plans on contested planets (top `NSTACK=10`). Optional `MIX` (plans vs idle opponent) and `STACKSRC`
(spread from existing stacks) are off.

### Timeout safety
First turn gets 250/550/750 ms (CodinGame grants ~1 s on turn 1). Regular turns: genPlans hardStops
at 6 / 13 / 22 ms, every greedy inner loop re-checks `elapsed()`. Measured max ~20 ms on regular
turns — comfortably under 50 ms, no crashes. The whole thing is env-var tunable (`env()`) for offline
parameter search.

### Strategy in one paragraph
*Model the turn as a simultaneous game: predict the opponent, enumerate both sides' plans, and play
minimax over a payoff matrix. Value positions by how they'll look after several turns of attrition
(don't grab what you can't hold), race for neutral territory by Voronoi proximity, prize connected
planets, and keep a defensible — not wasteful — unit margin.*

### Where v16 loses — the opening land-grab (log evidence, 2026-12-03)
A 7-game batch vs ranks 1–15 (full logs in `LOGS.md`) shows **one consistent failure mode**: the
matrix score `v` starts even and **goes negative in turns ~5–17, then compounds** to a blowout.
The only win (rank10) is the one game where `v` never went negative. Timing is safe everywhere
(≤13 ms). Spread is used 35–89% of turns, so under-spreading is *not* the issue — **we lose the
early territory race.** This matches the boss RE (top bots claim the frontier fast in turns 0–15).

Improvement target = **the opening**. Testable, lower-risk-on-v16 (attrition-settling guards against
overextension) hypotheses: (1) raise opening territory weight (`VOR` / new-planet value) for ~12
turns; (2) deeper `SETTLE` early; (3) stronger opponent modelling early. v16 is `env()`-tunable by
design → the intended method is an **offline parameter sweep / self-play harness**, not single-term
guesses on a handful of noisy games (that regressed twice already).

### v21 — adopt teammate v16c's MARGSAFE (anti-waste), SUBMITTED guarded (41901095)
The team arena entry was overwritten by a teammate's **v16c** (`V4h1nd4n1tr4`, 79% WR). Its one idea
we lacked: **`MARGSAFE=0.3`** — cut the margin reward on planets the enemy can't touch (no enemy on
the planet or any neighbour), so units aren't wasted thickening safe holdings. Folded it into v19.

- **Timing danger**: MARGSAFE's per-planet neighbour scan × the plan matrix is expensive. On an
  81-planet map v21 hit **73 / 66 / 58 ms** (limit 50) → would timeout-crash. v16c avoids this only
  because it lacks our `SETTLEX` settling. **Guarded**: MARGSAFE now runs only when `N < BIGMN(55)`;
  big maps fall back to proven-arena-safe v19 behaviour.
- **Benefit**: head-to-head vs v19 (small maps) = **0W-7D-1L** — no measurable gain (mostly mirror
  draws). So guarded-v21 ≈ v19 in strength; submitted mainly to gather live arena feedback.
- **Note**: replay timing is very noisy (same 81p map swung 15→73 ms across runs) — test machines
  are loaded; absolute ms from replays are unreliable. v19 itself ran 48 arena battles, no crashes.

### v19 — RESTORED as our best (reverted an over-correction)
Earlier I reverted v19's big-map margin boost (`BIGMW=2`) based on **one noisy replay** (−57 vs −41).
That was wrong: v19's **real arena result was our best — rank 56, 75% WR over 48 battles**. Real
multi-game arena signal >> a single non-deterministic replay. `BIGMW=2.0` restored.

### Team-submission note (per README workflow)
Arena submissions are shared and overwrite the team entry; anyone may resubmit the best version.
Snapshot ranks are **not comparable across time/%**: our v19 showed rank 56 @52%, teammate v16c
rank 180 @48% — yet v16c had the higher WR (79 vs 75). Judge by WR at similar %, not raw rank.

### v19 & v20 — big-map tweaks, TESTED via replay, BOTH REVERTED
Used `replay_game_id` to re-run the *exact* big-map games v18 lost (identical map/opponent) — the
only reliable way to A/B big maps (random sampling gives big maps ~15% of the time; caught 0/8 once).

Same 81-planet map (game 934627188), final planet margin:
| Version | change | final | max reach |
|---------|--------|-------|-----------|
| v18 | baseline | −41 | 35 |
| v19 | `BIGMW=2` margin boost on big maps | **−57** | 21 |
| v20 | `BIGOPEN=30` extend opening window | −47 | 15 |

**Both made it worse.** v19's defensibility boost made the bot *passive* (reach 35→21) — the same
"value holding over expanding → get overrun" trap that sank the earlier beam-bot experiments. v20's
longer opening push didn't raise expansion either (reach 15). **Conclusion: the big-map gap is
structural, not an eval-knob problem** — strong big-map opponents box us in early (reach 15–35 of
81 planets) and win ~−50 regardless. And since CodinGame ranks by **win/loss per battle, not score
margin**, these tweaks can't change rank (we lose the same battles). Both reverted; `BIGMW=1`,
`BIGOPEN=12` (inert). **`bot.cpp` = v18.**

Replay A/B is also noisy: hardStops are wall-clock, so the "same" map varies run-to-run — need
several replays per version to average out, which is expensive.

**Real paths forward (not blind eval tweaks):** (1) offline parameter sweep via the `env()` knobs
with a local referee/self-play harness; (2) structural big-map change (scale candidate-plan count
or opponent modelling with map size, using the spare ≤35 ms budget); (3) accept big maps as losses
and maximise small/mid-map wins (where v17's opening boost is a proven gain). Decision pending Traz.

### v18 vs top-20 batch (2026-12-03) — 3W 1D 15L, performance scales inversely with map size
Full logs + table in `LOGS.md`. Decisive finding: **big maps (60+ planets) are a catastrophe —
0/3, lose by ~47 planets, never even lead (peak +0.7)**; mid maps we lead then collapse
(rank14 +18→−12); small maps are our best (2/5). Root cause for all: **overextension — we grab thin
indefensible frontier and get attrited**, worst where there's the most open ground.

**→ Next improvement (decided): defensibility / anti-overextension scaled by map size** — penalize
holding more frontier than we can defend, dampen the opening boost on big maps, and/or raise the
unit-margin reward late. Guard behind a map-size test so small maps (which work) stay unchanged.
Big-map fixes are hard to validate on random sampling (~15% big) → favour forced big-map opponents
or an offline `env()` sweep.

### v18 — deeper settling on big maps (TESTED, KEPT — modest)
Targets the **big-map collapse** (Mode A): on 80+ planet / 80+ turn maps v17 won the opening then
lost its lead to slow 20+ turn erosion the `SETTLE=3` horizon couldn't see. v18 adds `SETTLEX=2`
extra attrition-settling steps when `N ≥ SETTLEN=60` (both `env()`-tunable). **By construction v18
is identical to v17 on maps <60 planets** — it can only change big-map play.

**Validation** (2026-12-03):
- Big map (81 planets) vs rank2: v18 peak lead **+18@t41 → final −5**, vs v17's **+13 → −12**.
  The collapse shrank (−12 → −5). Still a loss, so overextension isn't fully solved, but clearly
  better and no regression.
- Small/mid maps: byte-identical to v17 (mirror draws vs `me`, same opening losses vs real bots).
- Timing: big-map regular turns ≤28.6 ms (the 62 ms seen was turn 1, which has a ~550 ms budget —
  not a crash). Safe.
- **Kept as current `bot.cpp`.** Live arena submission is v17 (41898805); v18 not yet submitted.

**Still open — Mode B (small/mid-map opening loss):** on ~38-planet maps we still fall behind by
t9 (rank2 −20, rank5 −10). v17's opening boost helps but isn't decisive. Next target. Also big-map
overextension is only *reduced*, not fixed — a direct "don't hold more frontier than defensible"
penalty or real offline parameter tuning is the likely path.

### v17 — opening land-grab boost (TESTED, KEPT)
Targets the one consistent weakness (losing the opening). In `evaluate()`, the Voronoi
neutral-territory term is scaled by `OPENB=1.5` for the first `OPENT=12` turns:
`vorNow = VOR * (turnNo <= OPENT ? OPENB : 1.0)`. Both are `env()`-tunable. Attrition settling still
runs, so the boost never rewards indefensible grabs (why this is safe on v16 but regressed on the
beam bot).

**Validation** (2026-12-03):
- Head-to-head v17 vs v16 (`opponents:['me']`, 8 games): **2W 5D 1L, net +63 planets**, incl. a
  74-10; never blown out. (Draws = symmetric maps where the opening boost is moot.)
- vs top real bots: rank1 L 23-26 (close), rank2 **D 18-18**, rank5 **W 26-8** — better than v16,
  which lost all three (18-21, 16-17, 11-29). No regression vs aggressive opponents.
- Timing ≤16 ms. **Kept as current `bot.cpp`.** Not yet submitted (v16 = submission 41898219 is live).

### MIX experiment (v16.1) — tested, reverted
Enabling `MIX` (extra candidate plans vs an idle opponent, guarded to maps <55 planets to protect
big-map timing) gave 2W–4L incl. a rank-1 win (20-18) but also rank-2 blowouts (5-18, 6-31) where
stock v16 was a tight 16-17. No clear gain + overextension risk → reverted. `bot.cpp` is pristine
v16. Also pushed to the CodinGame IDE (overwrite) on user request.

---

## Superseded: "vNext" (cache + territory bounds + risk posture)

> This is the strategy of the latest bot (the one Traz is iterating on now). It is a major step up
> from the 41893881 beam-search version: same 3-phase adversarial beam, but with a **provable
> territory analysis**, a **transposition cache**, **adaptive risk posture**, and a **retuned
> evaluation** that explicitly discourages overextension. Local `traz/bot.cpp` does NOT yet match
> this — see "Sync note" at the end of this section.

### 1. Core loop (unchanged skeleton)
3-phase adversarial beam search, `BEAM_WIDTH = 8`, shortlist 12, 7 refinement passes, parentCount 3:
1. **Opening** (deadline 5 ms): our best moves ignoring the opponent.
2. **Opponent** (11 ms): their best replies to our top opening move.
3. **Final** (18 ms on maps ≥60 planets, else 22 ms): our best move vs the deduped reply set (≤5).

### 2. Evaluation returns a `Projection {score, margin}`
`simulate()` now returns both the heuristic **score** and the raw **territory margin** (planet
differential, `#ours − #theirs`). Separating "how good it feels" (score) from "who owns more
planets" (margin) lets the decision layer reason about the real objective directly.

### 3. Evaluation retuning — hold what you can defend, don't overextend
Per-planet `quality()` vs the 41893881 version:
- Presence up: `0.36·min(own, other+7)` (was 0.28) and `+0.45` flat (was 0.40).
- **Connectivity reward way up**: `0.37·min(degree, 7)` (was 0.20) — well-connected planets are
  prized (expansion surface + spread potential).
- Threatened-margin reward up: `(threatened?0.82:0.23)·min(own−other−1, 4)` (was 0.62/0.22).
- **NEW overextension penalty**: `if (adjacent[player] < adjacent[opponent] && own−other ≤ 2)
  value −= 1.55`. A thinly-held planet surrounded by enemy-controlled neighbors is punished — this
  is the explicit fix for the "grab indefensible planets and get run over" failure mode.
- Hub bonus back to `0.38·min(degree−3, 5)` (the 0.55 from the failed experiment is gone).
- **Adjacency-aware reinforcement**: when `own ≤ other` and reinforceable, the bonus is
  `roomToExpand/(other−own+1)` with `roomToExpand = 2.2` if we have local adjacency support, else
  `1.0`. Reinforce where we can actually win the neighborhood; don't throw units into a lost corner.

### 4. Rout term — win/lose by elimination
`if ((totalUnits[0]==0) != (totalUnits[1]==0)) score += ±600`. A board where exactly one side has
zero total units is near-terminal; the eval chases elimination and flees being eliminated.

### 5. Transposition cache (CPU optimization)
Each `search()` owns a 16384-entry hash cache keyed on the move (targets+spread). Identical
candidate moves (common across refinement passes and random mutations) are scored once. `simulate`
is the hot path — caching lets more of the time budget go to exploring new candidates.
`simulations` and `cache_hits` are logged every turn to monitor effectiveness.

### 6. Adaptive risk posture — play the scoreline
Candidate score = `mean + riskWeight·(lowest − mean)` over the reply set. Since `lowest ≤ mean`,
a **higher riskWeight = more worst-case weighting = more conservative**. `choose()` sets posture
from the projected margin (`simulate().margin`) across replies and the current board margin:
- **"relance"** (behind and projected to lose: `maxProjected<−3 && currentMargin<−4`) →
  `riskWeight = 0.10` — gamble for upside; stop fearing the worst case when you're already losing.
- **"protection"** (ahead and safe: `minProjected>4 && currentMargin>3`) → `riskWeight = 0.32` —
  protect the lead, weight the worst case more.
- **"equilibre"** (default) → `riskWeight = 0.26`.
- **Last turn** → `riskWeight = 0.45` — maximally conservative, lock in the result.

### 7. Provable territory bounds — `territoryBounds()` (the headline feature)
For a chosen move it computes a **guaranteed [lower, upper] bound on the final planet-margin over
ALL legal opponent replies** (not just the sampled 5). It bounds, per planet:
- enemy units `[enemyMin, enemyMax]` — enemyMin accounts for a possible spread-away, enemyMax for a
  full assign (+5 if assignable) plus +1 incoming from any neighbor that can launch;
- control `[controlMin, controlMax]` from our post-move units vs enemy bound;
- adjacency **influence** `[min, max]` summed over edges, then applies the same ±1 combat erosion
  the simulator uses.
This yields a rigorous worst/best case. It drives the per-turn **`verdict`** log
(`gain_garanti` / `perte_garantie_pour_ce_coup` / `favorable_simule` / …) and, critically:

### 8. Last-turn exact play
On the final turn the bot re-scans all beam candidates with `territoryBounds()` and switches to the
move that **maximizes the guaranteed lower bound** — preferring a provable gain, and escaping a
provable loss (`bounds.upper < 0 → pick any candidate with upper ≥ 0`). Endgame is played on proof,
not heuristics.

### 9. Adaptive time budget (timeout safety)
`budgetMs = size ≥ 60 ? 18 : 22`. Big maps get a tighter final deadline — directly targeting the
earlier 59/84-planet timeout crashes. Opening/opponent deadlines stay at 5/11 ms.

### 10. Rich structured logging (French, stderr via `clog`)
`ODC checkpoint=decision tour=… disponibles=… marge=… posture=… verdict=… proj_min/max=…
borne_min/max=… reponses=… simulations=… cache_hits=… us=… dispersion=<spread> cibles=<targets>`
plus an `init` line. Every lever (posture, bounds, cache, timing) is observable per turn.

### Strategy in one paragraph
*Hold planets you can actually defend (adjacency-aware, overextension-penalized), prize
well-connected planets, and chase/avoid elimination hard. Read the scoreline and shift between
gambling (behind) and protecting (ahead) by reweighting worst-case outcomes. Use a transposition
cache to afford more search, and in the endgame stop guessing — compute a provable territory bound
over every possible enemy reply and play the move with the best guaranteed outcome.*

### Sync note
Local `traz/bot.cpp` is still the 41893881 eval/search + logging (the failed-experiment eval was
reverted earlier this session). This vNext code was provided by Traz and is **not yet saved to the
repo**. Ask before overwriting `bot.cpp` or submitting.

---

## Submission History

| ID | Date | BEAM | Deadlines (ms) | Shortlist | Passes | Notes |
|----|------|------|----------------|-----------|--------|-------|
| baseline | — | 8 | 5/11/23 | 12 | 7 | original code |
| 41891279 | 2026-12-03 | 8 | 5/11/23 | 12 | 7 | rank 71; crashed vs Apollo |
| 41893004 | 2026-12-03 | 12 | 8/18/40 | 16 | 15 | rank 321→162; timeout crash on 59/84-planet maps |
| 41893881 | 2026-12-03 | 12 | 7/15/38 | 14 | 12 | rank 162 (56% done); **current** |

---

## Timeout-Crash Root Cause (2026-12-03)

**Submission 41893004** crashed with `Timeout: program did not provide 6 input lines in due time` on:
- Game 934270740: 59-planet map, crashed turn ~37; last safe turn was 30 at 48ms total
- Game 934269439: 84-planet map, crashed turn ~23; last safe turn was 22 at 43ms total

**Root cause**: Three code paths ran without deadline checks, so they could overshoot the 50ms CodinGame limit by one full refinement pass (~5-7ms) plus initial-scoring time (~3ms) on large maps:
1. `for (int target : reachable)` — initial scoring loop, no deadline check
2. `for (int source : sources)` inside the refinement parent loop — no deadline check
3. `for (int attempt : 8 random mutations)` — no deadline check

**Fix applied in 41893881**:
- Added `if (Clock::now() >= deadline) break/return` to all three loops
- Also added `if (replies.empty()) replies.push_back(Move{})` to prevent NaN-score crash when opponent search returns empty beam
- Reduced final deadline 40ms→38ms for extra safety margin
- Result: total timing stabilized at 7+8+23=38ms on 55-planet maps, well under 50ms

---

## Boss Strategy RE — 2026-12-03

Test games run with full per-turn logging (`[BOARD]`, `[OPP]`, `[MOVE]`, `[BEAM-*]`, `[DIV-*]`).

### Rank 1 — "Insomniacc" (agent_id 6951910) — game 934439881 (43 planets, we lost 9-34)

Full turn-by-turn breakdown from `[OPP]` inference logs:

| Turn | Our score | Their score | Our div | Opp div | Opp spread? | Our hubs | Their hubs |
|------|-----------|-------------|---------|---------|-------------|----------|------------|
| 0    | 1         | 1           | 1/5+sp  | —       | —           | 1        | 1          |
| 1    | 4         | 4           | 5/5+sp  | 4/5     | NONE        | 1        | 1          |
| 2    | 11        | 7           | 2/5     | 1/5     | **p19**     | 0        | 1          |
| 3    | 11        | 8           | 1/5     | 1/5     | NONE        | 0        | 2          |
| 4    | 11        | 9           | 2/5     | 2/5     | NONE        | 2        | 2          |
| 5    | 11        | 10          | 3/5     | 3/5     | NONE        | 2        | 1          |
| 7    | 12        | 13          | 2/5     | 3/5     | NONE        | 1        | 2          |
| 9    | 12        | 16          | 3/5     | 3/5     | **p22**     | 0        | 1          |
| 11   | 11        | 16          | 3/5     | 6/5*    | NONE        | 0        | 3          |
| 17   | 10        | 20          | 3/5     | 1/5     | **p1**      | 3        | 5          |
| 22   | 10        | 28          | 3/5     | 1/5     | **p15**     | 3        | 5          |
| 27   | 8         | 35          | 5/5     | 2/5     | **p4**      | 4        | 6          |

*div>5 means spread happened same turn (spread destination gains + assignments compound)

**Boss spread events**: turns 2 (p19), 9 (p22), 17 (p1), 22 (p15), 27 (p4) → spread every **5-7 turns**

**Boss assignment pattern on non-spread turns**: alternates between 1/5 (stacking a hub) and 2-4/5 (claiming neutral frontier planets)

**Hub count gap**: by turn 11, boss had 3 hubs to our 0. By turn 20, 6 to our 3.

### Rank 1 — Earlier games (agent_id 6951910)

**Game 934434950** (29 planets, we lost 7-22):
- Boss built 7 hubs by turn 15; we had 3
- Boss spread frequency: every 2-3 turns on this smaller map
- Boss diversity: 2-3/5 on assignment turns, all-spread on spread turns

**Pattern**: Boss alternates **hub buildup (stack 5)** ↔ **spread** every few turns. High hub count is the structural advantage — more spread events = more territory claimed.

### Rank 5 — "dembouz11" (agent_id 6957435) — earlier session

**Game** (~19 planets, we lost 6-13):
- Boss spread frequency: every 2-3 turns
- Boss avg diversity: 2.15/5 on non-spread turns
- Boss spread from planets 1, 10, 12, 4, 0, 7 across the game

---

## Strategy Analysis — What Makes Bosses Win

### Key finding: Spread is the game-defining action

Bosses use spread **every 2-7 turns** depending on map size. The spread action:
- Costs 5 units from hub
- Distributes 1 unit to ALL neighbors (avg 4-7 neighbors)
- Net: 4-7 new planet footholds for the cost of 5 units

A hub with 7 neighbors: spread gives 7 units placed at "cost" of 5. Net +2 unit footprint.
Most importantly, each claimed neighbor = +6 score swing and a new spawn point.

### Logging-confirmed findings (2026-12-03)

From per-turn `[BOARD]`/`[OPP]`/`[DIV]` logs:

**1. Hub count is the structural advantage**
- Boss consistently held 2-3× more hubs than us in first 10 turns
- By turn 11 (43-planet game): us=0 hubs, boss=3 hubs → game effectively decided

**2. Diversity candidate is correct but loses the final phase**
- `[DIV-opp]` rank = 1/13 on almost every turn → diversity is best when opponent is modeled
- `[DIV-final]` rank = 1-8/13 → frequently NOT chosen in final phase
- Root cause: opening beam (no opponent model) fills with stackers; final phase refines those

**3. Our spread is reactive, theirs is proactive**
- Boss spreads while still contested; we spread after building a safe lead

**4. Opening search overweights stacking**
- `[BEAM-open]` top candidate is typically 1/5 diversity
- Diversity-spread candidate gets pushed to rank 4-8 without opponent context

### Why our bot under-uses spread

The evaluation function correctly values spread when triggered. The issue is **search convergence**:
1. The opening beam (7ms budget, no opponent model) fills with "stack-on-best-planet" candidates
2. The diversity+spread candidate scores lower without opponent context
3. After beam convergence in opening, the final phase mostly refines the stacking strategy

The `[DIV-opp]` rank=1 tells us: **the search KNOWS diversity is better when it models the opponent**. The opening phase just doesn't see that yet.

### Why bosses expand faster

With the tolerance mechanic (each assignment decrements tolerance; at 0 the planet becomes unreachable), bosses MUST diversify eventually. They start doing it on turn 1-2, before tolerance runs out. We wait until forced.

Strategic advantage of early expansion: more planets = more possible spread hubs = compounding territorial advantage.

---

## Strategies from External Research

### From Cultist Wars (Zweer/codingame)
- **Priority boost for tolerance-critical planets**: planets near tolerance=0 should be defended first
- **Waste penalty for over-stacking**: diminishing returns beyond tolerance; better to spread

### From Platinum Rift Episode 1 (Zweer/codingame)
- **Spread-thin principle**: 1 unit on 5 new planets often > 5 units on 1 planet
- **High-degree gateway bonus**: planets with many neighbors (hubs) are worth amplified bonus for spread setup
- **Threat map**: track which planets face opponent pressure to prioritize reinforcement vs expansion

---

## Root-Cause Diagnosis (evidence-based, 2026-12-03)

Reading both full game logs (`LOGS.md`) pins the loss to **one structural failure**:

> **We never build safe hubs, so we can never spread, so we can never compound.**

### The smoking gun — hub count

Game 934439881 (43 planets): **we held 0 hubs through turn 11** while the boss built 3.
Game 934434950 (29 planets): we trailed on hubs every turn of the opening.
No hubs → no spread → no compounding expansion. The boss's hub lead *is* the game.

### Why we have no hubs: we stack on CONTESTED planets

Our "stack" move (`[22,22,22,22,22]`) pours 5 units into a single planet the opponent is
also fighting for. Combat erosion + the opponent's own assignments keep that planet from ever
settling into a stable ≥5-unit hub. We spend 5 units and end the turn with a contested, eroded
planet — not a launchpad. The boss instead claims **uncontested neutral frontier** planets:
each is a cheap, safe foothold, and the safe ones mature into spread hubs.

### The turn-by-turn proof (game 934439881)

- Turn 1: we played diversity `[4,6,8,14,16]` (5/5) → **turn 2 we led 11–7**.
- Turns 2–3: we reverted to stacking `[16,22,22,22,22]` then `[22,22,22,22,22]` → squandered it.
- Turn 7: boss overtakes 13–12 and never looks back.

The eval rewarded us for the turn-1 expansion, then told us to stop and stack. That reversal is
the bug.

### Why the eval prefers stacking (the core mechanism)

`[DIV-opp]` ranks **1/13** almost every turn, but `[DIV-final]` ranks **4–8/13**. Same structural
move, opposite verdict. The eval is **myopic (1-ply)**: it scores only the board one move deep, so
it cannot see that 5 lightly-held neutral planets *compound* next turn (reinforce → hub → spread).
It sees them as "5 contested planets that might flip" and prefers the "safe" guaranteed single
stack. Concretely, in `quality()`:

- The expansion bonuses (`0.20*degree`, margin bonus, hub bonus) are **gated behind `own > other`**.
  A 1-unit frontier planet the opponent is modeled to contest fails that gate and scores ~nothing.
- A 5-stack trivially satisfies `own > other`, so it collects every bonus.
- `0.28f * min(own, other + 7)` pays for raw unit count on a planet, rewarding over-stacking.

So the eval structurally overvalues "one strong planet" over "many owned planets," even though
raw territory (`6.0 * winner` per planet) already favors breadth. The quality differential, fully
weighted early (development ≈ 1.0), overrides it.

---

## Optimized Strategy — Prioritized Plan (PROPOSED — later TESTED & REJECTED)

> ⚠️ **Outcome**: P1–P5 below were implemented and tested on 2026-12-03 and **all regressed**.
> See "Experiments — Results" at the end of this document for what happened and why. The plan is
> kept here as a record of the hypothesis, not as a to-do list.

Theme: **make the 1-ply eval value what actually wins — safe hubs and uncontested expansion —
so the search stops stacking on contested planets.** Eval fixes come first; they move the needle
even if the search is unchanged, because the diversity candidate is already force-inserted into
every beam (it just scores too low today).

### P1 — Reward SAFE hubs, penalize CONTESTED stacking (HIGHEST IMPACT, eval)
The hub bonus currently fires on `own>=5 && degree>=4` regardless of threat. Split it by threat:
- **Safe hub** (own≥5, degree≥4, `!threatened`): large bonus — this is a spread launchpad.
- **Contested stack** (own≥5, `threatened`): shrink or remove the bonus, and add a mild waste
  penalty for units beyond what's needed to win — pouring units into a contested planet is the
  exact behavior that loses us games.

### P2 — Over-stacking diminishing returns (HIGH IMPACT, eval)
Cap the useful unit count per planet near `other + 1` (enough to own it plus a small buffer).
Units beyond that should score ~0 so the eval prefers spending them on a new planet. Directly
tilts the beam from `[22,22,22,22,22]` toward `[22, a, b, c, d]`.

### P3 — Explicit spread-potential term (HIGH IMPACT, eval)
Add value for owning a **safe planet with ≥5 units and neutral/winnable neighbors** — it will
claim them by spreading next turn. This is the compounding the 1-ply eval is blind to; we
approximate it with a cheap "next-turn reach" bonus instead of paying for real 2-ply search.

### P4 — Seed the opening beam with expansion first (MEDIUM IMPACT, search)
Generate the diversity and diversity+spread candidates **before** the per-planet stacking probes,
so the opening beam (which has no opponent model and loves stacks) doesn't fill with stackers that
then dominate refinement. Lower-risk once P1–P3 make diversity score competitively.

### P5 — Tolerance-aware expansion timing (LOW-MEDIUM, eval/search)
The boss expands on turns 1–2 before tolerance runs out. Nudge target ranking to claim a fresh
neutral planet while tolerance allows, rather than re-reinforcing a planet we already own.

### Out of scope for now
- **True 2-ply search**: too expensive (already using 38/50 ms). P3 approximates its benefit.
- **Resource/CPU**: confirmed healthy — ~38 ms/turn used, no idle; late-game idle only when we
  have already lost (reachable→0). Not worth changing.

---

## Experiments — Results (2026-12-03)

| # | Change | Layer | Result | Verdict |
|---|--------|-------|--------|---------|
| P1 | Safe-hub bonus vs contested-stack penalty | eval | regressed | **REJECTED** |
| P2 | Over-stacking diminishing returns `min(own,other+2)` | eval | regressed | **REJECTED** |
| P3 | Spread-potential (next-turn reach) bonus | eval | catastrophic (0-26) | **REJECTED** |
| P4 | Seed opening beam with expansion first | search | no measurable gain | reverted |
| P5 | Tolerance-aware fresh-neutral bonus | eval | regressed | **REJECTED** |

### What actually happened

Implemented P1–P5, then tested. **Every eval change made the bot worse**, not better:

- **P1+P2+P3+P5 together**: 0W–3L vs ranks 1/4/5 including **0-26** (we scored zero planets).
  Diagnosis: P3 rewarded the *state* of having a hub, so a 1-ply eval spent all 5 units
  stacking one "safe hub" instead of claiming territory — the opposite of the goal. P3's
  `claimable` counter also rewarded hubs surrounded by enemies (a bug).
- **After removing P3** (P1+P2+P5): 0W–6L vs ranks 1/2/3/5, with blowouts **1-79** and **4-38**
  vs rank 5 — where the **unmodified bot drew 19-19**. The contested-stack penalty (P1) + the
  over-stack cap (P2) made the bot under-defend; strong opponents simply ran it over.
- **Reverted eval to the proven 41893881 state**: vs rank 1 back to competitive (16-18), and
  vs `default` a clean **36-0 win**. Regression gone.

### Why the hypothesis failed (keep this — do not retry naively)

The breadth-over-stacking *reading of the logs was correct*, but it does **not** translate into
simple eval-term tweaks:

1. **A 1-ply eval cannot reward "future hubs."** Rewarding the hub *state* makes the search
   create that state immediately by stacking — unit-hoarding, the very failure we saw. The value
   of a hub is only realized by the *spread action*, which `evaluate()` already scores when a move
   includes a spread. A static hub bonus is therefore double-counting at best, a trap at worst.
2. **Penalizing stacking removes defense.** Contested stacking is sometimes *correct* (holding a
   key border planet). Blanket penalties made us passive and we got overrun. The existing eval
   weights are already a tuned, fragile balance — single-term nudges break it.
3. **Expansion is already available to the search.** The diversity candidate is force-inserted
   into every beam; when it's genuinely best (vs the opponent model) it *is* chosen (`[DIV-opp]`
   rank 1 → we do play 4-5/5 diversity on many turns). The bot expands when expansion wins; it
   stacks when the 1-ply eval says the contested planet matters more. That judgment is often right.

### Current code state

`bot.cpp` = the proven 41893881 eval + search, **plus strategic logging only** (no behavioral
change). Logging (`[BOARD]`/`[OPP]`/`[BEAM]`/`[DIV]`/`[MOVE]`) is stderr-only and does not affect
moves; ranked games strip stderr. Safe to keep for future analysis.

### Honest recommendation

**Do not submit.** None of the eval experiments beat the current submission (41893881, rank ~71).
The real levers are likely structural, not eval tuning:
- **Deeper / smarter search** (true 2-ply against a small opponent-reply set) so the bot can see
  the compounding the boss exploits — the eval genuinely cannot see it at 1-ply.
- **Better opponent modeling** in the reply set (the boss's spread-every-N-turns pattern).
Both are higher-effort, higher-risk, and should be prototyped and measured carefully (≥10 games
per candidate to beat map variance) before any ranked submission (Traz rule).
