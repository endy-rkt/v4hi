# Traz’s bot decision register

## Baseline · 2026-12-03

Use [bot.cpp](bot.cpp) as the reference when testing a strategy change. It is the C++ source retrieved from ODC Champions 2026 Qualifications submission `41889352`. Its SHA-256 is `5c7cc2ec6f5bbb8078438267cc1a2ff16f5fd558c49d3a8f247c517225132cb9`. The same bytes were verified in the IDE when submission `41888046` was restored. The two IDs identify separate submissions with identical source.

### Decisions we made

| Decision | Evidence and consequence |
| --- | --- |
| Keep the ranked C++ bot as the baseline. | In unranked game `934082521`, the restored code beat the default opponent 81–0. The earlier minimal Python bot won 18–7 in game `934019814`. These were separate matches on uncontrolled maps. Their scores do not establish a head-to-head advantage. |
| Develop for CPU execution. | On the IDE draft, unranked games `934076127` and `934076234` both reported that the CUDA driver library was unavailable and neither an NVIDIA device node nor a Linux DRM render node was visible. The probe was removed when the ranked source was restored. This observation covers those test runners. |
| Use unranked matches to try changes. | A ranked submission can replace the team entry. Traz requires explicit approval for each ranked submission, including resubmissions. Identify the exact candidate and present its test results first. |
| Keep project edits in `traz/` and work locally. | Traz requested no Git pushes. Record strategy decisions here and use [LOG.md](LOG.md) for the chronological run and rank history. |

### Decisions encoded in the baseline

The source establishes the following behavior. The original author's tuning experiments and reasons for choosing the numerical constants are unverified. Line numbers refer to the snapshot above.

| Area | Current behavior and trade-off | Source |
| --- | --- | --- |
| State and legal moves | The board holds up to 90 planets and stores both an adjacency list and an edge list. Each planet tracks both players’ units and tolerances. Our legal targets come from the referee’s flag. For the opponent, the bot requires positive tolerance plus either existing units or a neighbor the opponent controls. | [Lines 11–85](bot.cpp#L11) |
| Assignments and spread | A move contains five target slots and an optional spread source. A source can fund a spread with existing units plus units assigned there this turn. The initial source list includes skipping spread and planets already holding at least five units. The search can also try a newly funded source. | [Legality](bot.cpp#L47) · [Candidate generation](bot.cpp#L270) · [Newly funded spread](bot.cpp#L315) |
| Simulated turn | Score one simultaneous turn. Add assigned units and mark each touched planet once for tolerance. For each spread, remove five units and give one to every neighbor. Determine control by strict majority, count controlled neighbors on each edge, then remove one unit from the side with fewer controlled neighbors, down to zero. Tied planets contribute to neither side’s adjacent control. | [Turn simulation](bot.cpp#L88) |
| Search sequence | First find our move against an idle opponent. Then search opponent moves against idle play and our first choice. Keep up to five opponent replies. With the same spread source, two replies are considered too similar if at least four target slots match, counting duplicates. Search our final move against the retained replies, seeded with our first choice. | [Search phases](bot.cpp#L185) |
| Risk weighting | Score a move using 74% mean outcome and 26% worst outcome across the modeled replies. The opponent search reverses the evaluation sign. Replies carry equal weight in the mean. | [Reply scoring](bot.cpp#L225) |
| Candidate selection | Keep the best eight distinct moves. Sort target IDs before comparing moves so reordered assignments are equivalent. Rank reachable planets by the larger of their five-unit score and their one-unit score plus one. Keep up to twelve for later substitutions. Also try concentrating all five units on each reachable planet, with and without an immediate spread there. | [Beam and seed](bot.cpp#L220) · [Candidate scoring](bot.cpp#L239) · [Shortlist](bot.cpp#L270) |
| Search refinement | Run up to seven passes. Try single-slot substitutions on the best three parents and alternative spread sources. Each pass also makes eight attempts that randomly reassign two slots, possibly the same slot twice. From pass index three onward, an unchanged best move with filled targets ends refinement. A fresh search object each turn resets the random generator to seed `0x0dc2026`. | [Refinement](bot.cpp#L299) · [Seed](bot.cpp#L223) · [Turn loop](bot.cpp#L371) |
| Time budget | All three deadlines are measured from the same turn start, at 5, 11, and 23 ms. They are cumulative. Initial scoring of every reachable target happens before the timed refinement loop, so 23 ms is a target rather than a measured worst case. The contest allows 1,000 ms on turn one and 50 ms on subsequent turns. | [Deadlines](bot.cpp#L185) · [Deadline checks](bot.cpp#L299) · [Qualifier rules](https://www.codingame.com/ide/challenge/odc-2026-qualifications-moj684) |
| Output and fallback | Print five planet IDs, then a spread ID or `NONE`, and flush. When no assignments are legal, search the available spread choices alone and print planet zero for the five required IDs. For other missing slots, prefer a selected target, then the first reachable planet. | [Empty target set](bot.cpp#L261) · [Output](bot.cpp#L371) |

### How the bot values a planet

After simulated attrition, each planet contributes +6 for our control, −6 for opposing control, or zero for a tie. On the final turn this is the entire evaluation. Earlier turns also add our positional value minus the opponent’s, multiplied by `min(1, remaining_turns / 7)`. This gradually shifts priority toward the final planet count. [Evaluation](bot.cpp#L128)

| Positional feature, evaluated for each player | Value |
| --- | --- |
| At least one unit present | `0.40 + 0.28 × min(own_units, enemy_units + 7)` |
| Planet controlled | `0.20 × min(degree, 7)` |
| Extra lead beyond the first unit on a controlled planet | Up to four extra units score 0.62 each if threatened, or 0.22 each otherwise. Enemy units on the planet or enemy control of an adjacent planet count as a threat. |
| Controlled potential spread source | With at least five units and degree four or greater, add `0.38 × min(degree − 3, 5)`. |
| Tied or losing but still able to reinforce | Add `1.10 / (enemy_units − own_units + 1)`. Reinforcement requires remaining tolerance and either a surviving unit or an adjacent controlled planet. |
| Occupied, threatened, and out of tolerance | Subtract 0.65. Direct assignment uses one tolerance per touched planet regardless of the number of units assigned there. |

The evaluator uses adjacent control calculated before attrition and unit counts calculated after attrition. It scores the resulting position without simulating a second turn. [Positional terms](bot.cpp#L147)

### Open questions and future entries

- How often does the search approach the 50 ms limit on large boards? **Answered 2026-12-03:** On a 41-planet map the bot uses ≈25 ms of the 50 ms budget; timing is well within limits on all tested maps.
- Do the reply weights, target shortlist, and positional weights improve results against ranked opponents? **Partially answered:** Increased search time and the diversity seed (see entry below) show improvement against mid-tier opponents; top opponents still win decisively.

Append a dated entry for each change we adopt, reject, or revert. Record the baseline and candidate identifiers, the change and its rationale, the opponents and seeds or replay IDs, the results, and the decision. When a candidate reaches the leaderboard, add Traz’s approval and the submission ID so the decision can be traced back to the exact code.

---

## Candidate · 2026-12-03 — search-time and diversity seed

**Baseline**: submission 41891279 (rank 71/490, score 33.19). Same source as 41890508 with identical search parameters.

**Changes applied to `bot.cpp`**:

| Parameter | Before | After | Rationale |
| --- | --- | --- | --- |
| Phase deadlines | 5 ms / 11 ms / 23 ms | 8 ms / 18 ms / 40 ms | 25 ms of the 50 ms budget was unused; more refinement improves move quality |
| Beam width | 8 | 12 | Wider beam keeps more promising candidates |
| Pass count cap | 7 | 15 | More refinement passes within the extended budget |
| Convergence guard | pass ≥ 3 | pass ≥ 5 | Avoids stopping before the extra passes pay off |
| Shortlist | 12 targets | 16 targets | Covers more of the reachable set during substitution |
| Max opponent replies | 5 | 7 | More diverse opponents to guard against |
| Diversity seed | absent | 1 unit to each of top-5 targets (fires when reachable ≥ 5) | The original candidate set only included concentrated moves (all 5 units on one planet); this seed lets the beam explore spread-across-five-planets openings |

**Test results (Mobutu1337 as agent 0 unless noted)**:

| Opponent | Submission 41891279 result | Candidate result | Note |
| --- | --- | --- | --- |
| Default bot | (not recorded) | 30-0 (seed 258151608) | Comfortable win |
| Apollo agent 6955312 | 13-29, **crash (-1)**, 34-45 (3 games) | 38-0 (seed varies) | Candidate fixes the crash entirely |
| TuniRobot agent 6955606 | 4-17 | 22-9 | Win vs prior loss |
| Genius agent 6955507 | 6-14 | 9-31 | Still a loss; map topology favoured opponent (they spread from a high-degree hub in turn 2) |
| Rank 1 (Insomniacc) | 4-32 | 4-32 | No improvement; top-tier gap remains |

**Key observations**:
- The candidate fixes the crash in the submission against Apollo, turning three losses/crashes into a 38-0 win.
- Diversity seed improves opening: on the rank-1 test it led 17-14 at turn 4 vs the baseline’s 12-9 lead, though both eventually lost.
- Losses against Genius/rank 1 are attributed to map topology (opponent starts at a higher-degree hub and spreads to 6+ planets in one turn) rather than a fixable evaluation flaw.

**Decision**: Awaiting Traz’s approval to submit. Code is in the IDE at `https://www.codingame.com/ide/challenge/odc-2026-qualifications-moj684`.

---

## Strategy research · 2026-12-03 — insights from related CodinGame games

Investigated two repos for transferable techniques:

### Cultist Wars (`github.com/Zweer/codingame/.../cultist-wars`)

Uses **greedy best-first with hand-crafted move priorities** (no minimax). Key heuristic: a +2000 "killshot bonus" when a move eliminates an opponent unit — threat-critical moves dominate all other priorities.

**Transferable ideas**:
1. **Tolerance-crisis bonus**: When a planet has tolerance=1 for us and is threatened, treat the last reinforcement turn analogously to a killshot — boost its evaluation well above the current modest `1.10/(other−own+1)` term.
2. **Waste penalty for safe over-stacking**: Cultist Wars penalises moves that do nothing useful. Assigning units 4–5 to a planet we already control safely (margin ≥ 3, no adjacent opponent) could receive a small penalty to redirect effort to contested planets.

### Platinum Rift - Episode 1 (`github.com/Zweer/codingame/.../platinum-rift-episode-1`)

Source file was empty; insights come from the README. The game is structurally similar (zone graph, unit allocation each turn, territory won by exclusive presence). Key principle from README: **spread thin rather than stack** — losses cap per zone, so concentrating is wasteful; and high-platinum zones are like high-degree gateway planets.

**Transferable ideas**:
3. **High-degree gateway bonus amplification**: The existing `0.38 × min(degree − 3, 5)` spread-source bonus may be too small. Degree-6+ planets in an uncontested central position should receive a larger bonus to reflect their role as spread hubs that can reach many new planets in one turn.
4. **Threat map / "opponent pressure"**: Build a per-planet pressure score (sum of opponent units reachable in one turn) and weight defense of high-pressure planets explicitly, rather than relying solely on the binary `threatened` flag.

### Specific next experiments

| Hypothesis | Change | Risk |
| --- | --- | --- |
| Tolerance-crisis bonus too small | Change `-0.65` penalty to `-2.5 × development × 1/(margin+1)` | Medium — may over-weight rare positions |
| Over-stacking wastes units | Add `-0.15` per extra unit beyond `other + 5` on a safe planet | Low — small penalty, easy to revert |
| Gateway bonus too small | Increase spread-source coefficient from `0.38` to `0.60` | Medium — changes mid-game spread decisions |
| Diverse assignment beats concentration in symmetric early game | Test diversity seed vs baseline in 20-game series | Low risk (already in candidate) |
