# Guide — ODC Champions 2026 Qualifications (bot C++)

Concours : `odc-2026-qualifications-moj684`, fin le 03/12/2026 à 15:00 UTC.
Langage du bot : **C++** (compilé par CodinGame). Dossier : `~/codingame/odc2026/`.
Règle : **aucune soumission sans ton accord.**

> **Contenu du dossier** — `felana_bot.cpp` : bot final à coller/soumettre sur CodinGame (langage C++).
> `bot_dev.cpp` : source de développement (moteur + arène `-DARENA` + outil d'imitation `-DTEACH`).
> `tools/` : scripts de test en ligne, banc à seeds fixes, rejeu, simulateur Python. `maps.txt` : vraies cartes collectées.
> Les scripts lisent le jeton CodinGame dans `~/.config/codingame/token` (jamais stocké ici). Pour compiler l'arène : `-Itools/inc`.

---

## 1. Les règles exactes (vérifiées sur de vraies parties)

Le simulateur (`bot.cpp`, fonction `step`) reproduit le moteur officiel sans aucun écart, testé sur 110 tours de vraies parties.
Points qui ne sont pas évidents dans l'énoncé :

| Règle | Comportement réel |
|---|---|
| Contrôle | celui qui a **strictement plus** d'unités. **Égalité = planète neutre** (même si tu la contrôlais avant). |
| Affectation | 5 lignes = 5 unités. On peut mettre les 5 sur la même planète. |
| Tolérance | baisse de **1 par planète et par tour**, pas par unité : empiler 5 unités ne coûte qu'1 point de tolérance. |
| Cibles valides | calculées **au début du tour** (tolérance > 0 et (unités > 0 ou voisine d'une planète contrôlée)). Une cible invalide est ignorée, et l'unité est perdue. |
| Spread | exige ≥ 5 unités **après** l'affectation du tour, donc « 5 sur X + spread X » fonctionne même si X était vide. −5 sur X, +1 sur chaque voisine. |
| Ordre | affectations des 2 joueurs → spreads → contrôle → érosion **simultanée** (calculée sur le contrôle après les spreads). |
| Érosion | sur chaque planète, le joueur qui contrôle **moins de voisines** que l'adversaire perd 1 unité (y compris sur ses propres planètes). |
| Cartes | symétriques (planète i ↔ i^1), départs en miroir, N = 16 à 90 planètes, N tours. |

## 2. Stratégies qui comptent (par ordre d'importance)

1. **Expansion d'ouverture rapide.** « 5 unités sur une planète carrefour + spread depuis elle » donne 1 unité sur chaque voisine, donc deg(X) planètes neutres capturées en un tour. Les meilleurs bots ont ~10 planètes au tour 3 ; les versions faibles en ont 6.
2. **Mettre 1 unité sur chacune de plusieurs planètes neutres** est souvent meilleur que tout empiler : une unité suffit pour capturer une planète neutre.
3. **Territoire compact, pas d'îlots.** L'érosion retire 1 unité par tour sur toute planète entourée majoritairement par l'adversaire. Nos défaites viennent d'une perte d'environ 1,5 unité de plus par tour que l'adversaire, sur toute la partie.
4. **Économie de tolérance.** Chaque planète n'accepte que 5 tours d'affectation. Empiler coûte moins de tolérance que disperser. En fin de partie, garder des planètes où l'on peut encore poser des unités, sinon on perd 5 unités de revenu par tour.
5. **Spread des carrefours (degré ≥ 4–5).** Bilan net : deg − 5 unités, plus de la présence (des planètes atteignables sans dépenser de tolérance).
6. **Défense ciblée.** L'adversaire peut poser 5 unités sur une seule planète atteignable : une marge ≤ 5 est menacée. Il ne peut en attaquer qu'une par tour (hors spread).
7. **Dernier tour.** Seul le nombre de planètes contrôlées compte. Un spread final peut retourner plusieurs planètes neutres ou à égalité d'un coup.

## 3. Optimisations techniques du bot

- **Moteur rapide** : tableaux fixes `int16`, adjacence compacte (CSR), environ 1,5 µs par simulation de tour, ~20 000 coups évalués par tour en 38 ms.
- **Recherche** : hill-climbing (mutations de cibles et de spread), initialisé avec « spread seul », « 5 sur une planète ± spread » et « glouton unité par unité ».
- **Modèle d'adversaire maximin** (`robust=6, aMin=1`) : mes 12 meilleurs coups contre les 6 meilleures réponses adverses, on garde le meilleur pire cas. +17 % contre une prédiction unique en arène.
- **Projection passive** (`pas=3`) : après le coup, simuler 3 tours sans action pour voir l'érosion. +20 % en arène.
- **Budget temps** : 700 ms au tour 1, 38 ms ensuite (limite 50 ms), vérifié sur CodinGame (max mesuré ~25 ms).
- **Ce qui n'a PAS marché** (testé) : termes « menace/attaque » mal calibrés, rollouts longs avec politique simplifiée (3 à 17 %), réglage par imitation des experts, terme d'érosion explicite, anticipation d'un tour avec politique gloutonne.

## 4. Mode d'emploi des outils

```bash
cd ~/codingame/odc2026
Z=~/.local/zig/zig
# Arène locale (auto-jeu, cartes réelles + aléatoires), param A vs B, 15 cartes × 2 sièges :
$Z c++ -O2 -std=c++17 -Iinc -DARENA bot.cpp -o arena
./arena "pas=3,robust=6" "pas=0" 15 7
# Créer une version avec des paramètres figés :
./variant.sh "wUnit=0.5,pas=3,robust=6,aMin=1" vX.cpp
# Une partie test en ligne contre un joueur (agent_id dans topn.txt) :
./cg.sh vX.cpp C++ <agent_id>
# Banc en ligne à cartes fixes (top 6 × 3 seeds) et comparaison appariée :
N=6 ./bench.sh vX.cpp X > bench_X.txt; ./cmp.sh P1b X
# Rejouer une partie dans le simulateur (contrôle et unités à chaque tour) :
python3 replay.py logs/<fichier>.txt
```

Paramètres (`Params` dans `bot.cpp`) : `wCtrl` (planète), `wDeg` (degré), `wUnit` (unités), `wFront` (front), `wThreat`/`wAtk` (marges), `wReach`/`wCap` (capacité), `wEro` (érosion), `pas` (tours passifs), `robust` (K du maximin), `aMin` (pessimisme), `oppFrac`, `mdepth`, `roll`.

## 5. Pour avoir le meilleur score

1. Soumettre **tôt** une version solide : le classement se calcule sur des centaines de parties, et un bot non soumis n'est pas classé.
2. Ne garder une nouvelle version que si elle bat l'ancienne **sur les mêmes cartes et contre les mêmes adversaires** (`bench.sh` + `cmp.sh`). L'auto-jeu seul trompe.
3. Après une soumission, lire `/battles`, rejouer les défaites (`replay.py`) et chercher le tour où l'écart se creuse.
4. Respecter les limites : 30 tests/min, 100/15 min, 300/h, 5 soumissions/5 min.

Il n'existe pas de méthode infaillible : c'est un jeu simultané contre des adversaires qui changent de code toute la journée. La méthode la plus sûre est de mesurer chaque changement sur les mêmes cartes, et de ne garder que ce qui gagne.
