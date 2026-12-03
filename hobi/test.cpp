#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

using namespace std;

constexpr int MAX_PLANETS = 90;
constexpr int UNIT_BUDGET = 5;

struct Planet {
    array<int, 2> units{};
    array<int, 2> tolerance{};
    bool canAssign = false;
};

struct Move {
    array<int, UNIT_BUDGET> targets{};
    int spread = -1;

    Move() { targets.fill(-1); }
    bool operator==(const Move& other) const {
        return targets == other.targets && spread == other.spread;
    }
};

struct Projection {
    float score;
    int margin;
};

struct Bounds {
    int lower = 0;
    int upper = 0;
};

struct Board {
    int size;
    int turn = 0;
    vector<vector<int>> neighbors;
    vector<pair<int, int>> edges;
    array<Planet, MAX_PLANETS> planets{};
    array<vector<int>, 2> reachable;
    array<vector<int>, 2> spreadSources;

    explicit Board(int size) : size(size), neighbors(size) {}

    void addEdge(int first, int second) {
        edges.emplace_back(first, second);
        neighbors[first].push_back(second);
        neighbors[second].push_back(first);
    }

    bool canSpread(int player, const Move& move, int source) const {
        return source < 0 || planets[source].units[player] +
            count(move.targets.begin(), move.targets.end(), source) >= UNIT_BUDGET;
    }

    bool readTurn() {
        for (int index = 0; index < size; ++index) {
            Planet& planet = planets[index];
            if (!(cin >> planet.units[0] >> planet.tolerance[0]
                      >> planet.units[1] >> planet.tolerance[1] >> planet.canAssign)) {
                return false;
            }
        }

        for (int player = 0; player < 2; ++player) {
            reachable[player].clear();
            spreadSources[player].clear();
            spreadSources[player].push_back(-1);
            for (int index = 0; index < size; ++index) {
                const Planet& planet = planets[index];
                bool canAssign = planet.canAssign;
                if (player == 1) {
                    canAssign = planet.tolerance[1] > 0 &&
                        (planet.units[1] > 0 || any_of(
                            neighbors[index].begin(), neighbors[index].end(),
                            [&](int neighbor) {
                                const auto& units = planets[neighbor].units;
                                return units[1] > units[0];
                            }));
                }
                if (canAssign) {
                    reachable[player].push_back(index);
                }
                if (planet.units[player] >= UNIT_BUDGET) {
                    spreadSources[player].push_back(index);
                }
            }
        }
        return true;
    }

    Projection simulate(const Move& ours, const Move& theirs) const {
        array<array<int, 2>, MAX_PLANETS> units;
        array<array<int, 2>, MAX_PLANETS> spent{};
        for (int index = 0; index < size; ++index) {
            units[index] = planets[index].units;
        }

        const array<const Move*, 2> moves{&ours, &theirs};
        for (int player = 0; player < 2; ++player) {
            const Move& move = *moves[player];
            for (int target : move.targets) {
                if (target >= 0) {
                    ++units[target][player];
                    spent[target][player] = 1;
                }
            }
            if (move.spread >= 0) {
                units[move.spread][player] -= UNIT_BUDGET;
                for (int neighbor : neighbors[move.spread]) {
                    ++units[neighbor][player];
                }
            }
        }

        array<int, MAX_PLANETS> owner;
        for (int index = 0; index < size; ++index) {
            const auto& count = units[index];
            owner[index] = (count[0] > count[1]) - (count[1] > count[0]);
        }

        array<array<int, 2>, MAX_PLANETS> adjacentControl{};
        for (auto [first, second] : edges) {
            if (owner[first] != 0) {
                ++adjacentControl[second][owner[first] < 0];
            }
            if (owner[second] != 0) {
                ++adjacentControl[first][owner[second] < 0];
            }
        }

        const int remaining = size - turn - 1;
        const float development = min(1.0f, remaining / 7.0f);
        float score = 0.0f;
        array<int, 2> totalUnits{};
        int territoryMargin = 0;

        for (int index = 0; index < size; ++index) {
            auto count = units[index];
            const auto& adjacent = adjacentControl[index];
            if (adjacent[0] != adjacent[1]) {
                int losingPlayer = adjacent[0] > adjacent[1];
                count[losingPlayer] = max(0, count[losingPlayer] - 1);
            }

            totalUnits[0] += count[0];
            totalUnits[1] += count[1];
            int margin = count[0] - count[1];
            int winner = (margin > 0) - (margin < 0);
            territoryMargin += winner;
            score += 6.0f * winner;
            if (remaining == 0) {
                continue;
            }

            int degree = static_cast<int>(neighbors[index].size());
            auto quality = [&](int player) {
                int opponent = 1 - player;
                int own = count[player];
                int other = count[opponent];
                int tolerance = planets[index].tolerance[player] - spent[index][player];
                bool canReinforce = tolerance > 0 && (own > 0 || adjacent[player] > 0);
                bool threatened = other > 0 || adjacent[opponent] > 0;
                float value = 0.0f;
                if (own > 0) {
                    value += 0.36f * min(own, other + 7);
                    value += 0.45f;
                }
                if (own > other) {
                    value += 0.37f * min(degree, 7);
                    value += (threatened ? 0.82f : 0.23f) * min(own - other - 1, 4);
                    if (adjacent[player] < adjacent[opponent] && own - other <= 2) {
                        value -= 1.55f;
                    }
                    if (own >= UNIT_BUDGET && degree >= 4) {
                        value += 0.38f * min(degree - 3, 5);
                    }
                }
                if (canReinforce && own <= other) {
                    float roomToExpand = adjacent[player] >= adjacent[opponent] ? 2.2f : 1.0f;
                    value += roomToExpand / (other - own + 1);
                }
                if (tolerance == 0 && own > 0 && threatened) {
                    value -= 0.65f;
                }
                return value;
            };
            score += development * (quality(0) - quality(1));
        }
        if ((totalUnits[0] == 0) != (totalUnits[1] == 0)) {
            score += totalUnits[0] == 0 ? -600.0f : 600.0f;
        }
        return {score, territoryMargin};
    }

    // Encadre le différentiel de planètes pour toutes les réponses légales.
    Bounds territoryBounds(const Move& ours) const {
        array<int, MAX_PLANETS> own{};
        array<bool, MAX_PLANETS> canAssign{};
        array<bool, MAX_PLANETS> canLaunch{};
        array<int, MAX_PLANETS> enemyMin{};
        array<int, MAX_PLANETS> enemyMax{};
        array<int, MAX_PLANETS> controlMin{};
        array<int, MAX_PLANETS> controlMax{};
        array<int, MAX_PLANETS> influenceMin{};
        array<int, MAX_PLANETS> influenceMax{};
        for (int target : reachable[1]) {
            canAssign[target] = true;
        }
        for (int index = 0; index < size; ++index) {
            canLaunch[index] = planets[index].units[1] >= UNIT_BUDGET || canAssign[index];
            own[index] = planets[index].units[0];
        }
        for (int target : ours.targets) {
            if (target >= 0) {
                ++own[target];
            }
        }
        if (ours.spread >= 0) {
            own[ours.spread] -= UNIT_BUDGET;
            for (int target : neighbors[ours.spread]) {
                ++own[target];
            }
        }
        auto owner = [](int mine, int theirs) {
            return (mine > theirs) - (mine < theirs);
        };
        for (int index = 0; index < size; ++index) {
            int units = planets[index].units[1];
            bool incoming = any_of(neighbors[index].begin(), neighbors[index].end(),
                [&](int neighbor) { return canLaunch[neighbor]; });
            enemyMin[index] = canLaunch[index] ? max(0, units - UNIT_BUDGET) : units;
            enemyMax[index] = units + (canAssign[index] ? UNIT_BUDGET : 0) + incoming;
            controlMin[index] = owner(own[index], enemyMax[index]);
            controlMax[index] = owner(own[index], enemyMin[index]);
        }
        for (auto [first, second] : edges) {
            influenceMin[first] += controlMin[second];
            influenceMin[second] += controlMin[first];
            influenceMax[first] += controlMax[second];
            influenceMax[second] += controlMax[first];
        }
        Bounds bounds;
        for (int index = 0; index < size; ++index) {
            bounds.lower += owner(max(0, own[index] - (influenceMin[index] < 0)),
                                  max(0, enemyMax[index] - (influenceMin[index] > 0)));
            bounds.upper += owner(max(0, own[index] - (influenceMax[index] < 0)),
                                  max(0, enemyMin[index] - (influenceMax[index] > 0)));
        }
        return bounds;
    }
};

class Search {
public:
    explicit Search(const Board& board) : board(board) {}

    Move choose() {
        const auto start = Clock::now();
        const vector<Move> own = search(0, {Move{}}, start + chrono::milliseconds(5));
        const vector<Move> opponent =
            search(1, {Move{}, own.front()}, start + chrono::milliseconds(11));

        vector<Move> replies;
        for (const Move& move : opponent) {
            if (none_of(replies.begin(), replies.end(), [&](const Move& reply) {
                int matches = 0;
                auto first = move.targets.begin();
                auto second = reply.targets.begin();
                while (first != move.targets.end() && second != reply.targets.end()) {
                    if (*first < *second) {
                        ++first;
                    } else if (*second < *first) {
                        ++second;
                    } else {
                        ++matches;
                        ++first;
                        ++second;
                    }
                }
                return matches >= 4 && move.spread == reply.spread;
            })) {
                replies.push_back(move);
                if (replies.size() == 5) {
                    break;
                }
            }
        }
        int currentMargin = 0;
        for (int index = 0; index < board.size; ++index) {
            auto units = board.planets[index].units;
            currentMargin += (units[0] > units[1]) - (units[0] < units[1]);
        }
        int minProjected = board.size;
        int maxProjected = -board.size;
        for (const Move& reply : replies) {
            int margin = board.simulate(own.front(), reply).margin;
            minProjected = min(minProjected, margin);
            maxProjected = max(maxProjected, margin);
        }

        const bool lastTurn = board.turn + 1 == board.size;
        const int budgetMs = board.size >= 60 ? 18 : 22;
        const char* posture = "equilibre";
        if (maxProjected < -3 && currentMargin < -4) {
            posture = "relance";
            riskWeight = 0.10f;
        } else if (minProjected > 4 && currentMargin > 3) {
            posture = "protection";
            riskWeight = 0.32f;
        }
        if (lastTurn) {
            riskWeight = 0.45f;
        }

        vector<Move> choices = search(0, replies, start + chrono::milliseconds(budgetMs), own.front());
        Move selected = choices.front();
        Bounds bounds = board.territoryBounds(selected);
        if (lastTurn) {
            for (const Move& candidate : choices) {
                Bounds other = board.territoryBounds(candidate);
                if (other.lower > bounds.lower && (other.lower > 0 || bounds.upper < 0)) {
                    selected = candidate;
                    bounds = other;
                } else if (bounds.upper < 0 && other.upper >= 0) {
                    selected = candidate;
                    bounds = other;
                }
            }
        }
        minProjected = board.size;
        maxProjected = -board.size;
        for (const Move& reply : replies) {
            int margin = board.simulate(selected, reply).margin;
            minProjected = min(minProjected, margin);
            maxProjected = max(maxProjected, margin);
        }
        const char* result = "incertain";
        if (lastTurn && bounds.lower > 0) {
            result = "gain_garanti";
        } else if (lastTurn && bounds.upper < 0) {
            result = "perte_garantie_pour_ce_coup";
        } else if (minProjected > 0) {
            result = "favorable_simule";
        } else if (maxProjected < 0) {
            result = "defavorable_simule";
        } else if (minProjected == 0 && maxProjected == 0) {
            result = "egalite_simulee";
        }
        auto micros = chrono::duration_cast<chrono::microseconds>(Clock::now() - start).count();
        clog << "ODC checkpoint=decision tour=" << board.turn + 1
             << " disponibles=" << board.reachable[0].size() << " marge=" << currentMargin
             << " posture=" << posture << " verdict=" << result
             << " proj_min=" << minProjected << " proj_max=" << maxProjected
             << " borne_min=" << bounds.lower << " borne_max=" << bounds.upper
             << " reponses=" << replies.size() << " simulations=" << simulations
             << " cache_hits=" << cacheHits << " us=" << micros
             << " dispersion=" << selected.spread << " cibles=";
        for (int i = 0; i < UNIT_BUDGET; ++i) {
            if (i) {
                clog << ',';
            }
            clog << selected.targets[i];
        }
        clog << '\n' << flush;
        return selected;
    }

private:
    using Clock = chrono::steady_clock;
    static constexpr int BEAM_WIDTH = 8;
    const Board& board;
    mt19937 random{0x0dc2026};
    float riskWeight = 0.26f;
    int simulations = 0;
    int cacheHits = 0;
    static constexpr size_t CACHE_SIZE = 16384;

    struct CacheEntry {
        uint64_t key = 0;
        float value = 0;
    };

    vector<Move> search(int player, const vector<Move>& replies, Clock::time_point deadline,
                        Move initial = Move{}) {
        // Le cache est propre à cette recherche et à son ensemble de réponses.
        array<CacheEntry, CACHE_SIZE> cache{};
        auto score = [&](const Move& move) {
            uint64_t key = static_cast<uint64_t>(move.spread + 2);
            for (int target : move.targets) {
                key = (key << 7) | static_cast<uint64_t>(target + 1);
            }
            uint64_t hash = key;
            hash ^= hash >> 30;
            hash *= 0xbf58476d1ce4e5b9ULL;
            hash ^= hash >> 27;
            CacheEntry& entry = cache[hash & (CACHE_SIZE - 1)];
            if (entry.key == key) {
                ++cacheHits;
                return entry.value;
            }

            float total = 0.0f;
            float lowest = 1e9f;
            for (const Move& reply : replies) {
                float value = player == 0 ? board.simulate(move, reply).score
                                          : -board.simulate(reply, move).score;
                ++simulations;
                total += value;
                lowest = min(lowest, value);
            }
            float mean = total / static_cast<float>(replies.size());
            float value = mean + riskWeight * (lowest - mean);
            entry = {key, value};
            return value;
        };

        vector<pair<float, Move>> best;
        auto consider = [&](Move move) {
            if (!board.canSpread(player, move, move.spread)) {
                move.spread = -1;
            }
            sort(move.targets.begin(), move.targets.end());
            if (any_of(best.begin(), best.end(), [&](const auto& entry) {
                return entry.second == move;
            })) {
                return;
            }
            float value = score(move);
            auto position = find_if(best.begin(), best.end(),
                [&](const auto& entry) { return value > entry.first; });
            if (position != best.end() || static_cast<int>(best.size()) < BEAM_WIDTH) {
                best.insert(position, {value, move});
                if (static_cast<int>(best.size()) > BEAM_WIDTH) {
                    best.pop_back();
                }
            }
        };

        const vector<int>& reachable = board.reachable[player];
        const vector<int>& sources = board.spreadSources[player];
        if (reachable.empty()) {
            for (int source : sources) {
                Move move;
                move.spread = source;
                consider(move);
            }
        } else {
            vector<pair<float, int>> targetValues;
            for (int target : reachable) {
                Move probe;
                probe.targets.back() = target;
                float oneUnit = score(probe);
                probe.targets.fill(target);
                float fiveUnits = score(probe);
                targetValues.emplace_back(max(fiveUnits, oneUnit + 1.0f), target);
                consider(probe);
                probe.spread = target;
                consider(probe);
            }
            if (initial.targets[0] >= 0) {
                consider(initial);
            }

            sort(targetValues.rbegin(), targetValues.rend());
            vector<int> targets;
            for (size_t index = 0; index < min<size_t>(12, targetValues.size()); ++index) {
                targets.push_back(targetValues[index].second);
            }

            const Move bestAssignments = best.front().second;
            for (int source : sources) {
                Move move = bestAssignments;
                move.spread = source;
                consider(move);
            }

            for (int pass = 0; pass < 7 && Clock::now() < deadline; ++pass) {
                vector<pair<float, Move>> parents = best;
                int parentCount = min(3, static_cast<int>(parents.size()));
                for (int parentIndex = 0; parentIndex < parentCount; ++parentIndex) {
                    Move parent = parents[parentIndex].second;
                    for (int target : targets) {
                        if (Clock::now() >= deadline) {
                            return movesFrom(best);
                        }
                        Move move = parent;
                        for (int slot = 0; slot < UNIT_BUDGET; ++slot) {
                            if (slot && parent.targets[slot] == parent.targets[slot - 1]) {
                                continue;
                            }
                            move.targets[slot] = target;
                            consider(move);
                            if (target != move.spread && !board.canSpread(player, parent, target)
                                && board.canSpread(player, move, target)) {
                                move.spread = target;
                                consider(move);
                                move.spread = parent.spread;
                            }
                            move.targets[slot] = parent.targets[slot];
                        }
                    }
                    for (int source : sources) {
                        Move move = parent;
                        move.spread = source;
                        consider(move);
                    }
                }

                for (int attempt = 0; attempt < 8; ++attempt) {
                    Move move = parents[random() % parents.size()].second;
                    move.targets[random() % UNIT_BUDGET] = targets[random() % targets.size()];
                    move.targets[random() % UNIT_BUDGET] = targets[random() % targets.size()];
                    consider(move);
                }
                if (pass >= 3 && best.front().second == parents.front().second &&
                    best.front().second.targets[0] >= 0) {
                    break;
                }
            }
        }

        return movesFrom(best);
    }

    static vector<Move> movesFrom(const vector<pair<float, Move>>& best) {
        vector<Move> result;
        for (const auto& entry : best) {
            result.push_back(entry.second);
        }
        return result;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int planetCount, edgeCount;
    if (!(cin >> planetCount >> edgeCount)) {
        return 0;
    }
    Board board(planetCount);
    for (int edge = 0; edge < edgeCount; ++edge) {
        int first, second;
        cin >> first >> second;
        board.addEdge(first, second);
    }

    clog << "ODC checkpoint=init planetes=" << planetCount << " liens=" << edgeCount
         << " budget_ms=" << (planetCount >= 60 ? 18 : 22)
         << " fils=1 cache_entrees=16384\n";
    while (board.readTurn()) {
        Move move = Search(board).choose();
        int fallback = 0;
        if (!board.reachable[0].empty()) {
            fallback = board.reachable[0].front();
            for (int target : move.targets) {
                if (target >= 0) {
                    fallback = target;
                    break;
                }
            }
        }
        for (int target : move.targets) {
            cout << (target >= 0 ? target : fallback) << '\n';
        }
        if (move.spread >= 0) {
            cout << move.spread << '\n';
        } else {
            cout << "NONE\n";
        }
        cout.flush();
        ++board.turn;
    }
    return 0;
}
