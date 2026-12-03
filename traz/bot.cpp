#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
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

    float evaluate(const Move& ours, const Move& theirs) const {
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

        for (int index = 0; index < size; ++index) {
            auto count = units[index];
            const auto& adjacent = adjacentControl[index];
            if (adjacent[0] != adjacent[1]) {
                int losingPlayer = adjacent[0] > adjacent[1];
                count[losingPlayer] = max(0, count[losingPlayer] - 1);
            }

            int margin = count[0] - count[1];
            int winner = (margin > 0) - (margin < 0);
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
                    value += 0.28f * min(own, other + 7);
                    value += 0.40f;
                }
                if (own > other) {
                    value += 0.20f * min(degree, 7);
                    value += (threatened ? 0.62f : 0.22f) * min(own - other - 1, 4);
                    if (own >= UNIT_BUDGET && degree >= 4) {
                        value += 0.38f * min(degree - 3, 5);
                    }
                }
                if (canReinforce && own <= other) {
                    value += 1.10f / (other - own + 1);
                }
                if (tolerance == 0 && own > 0 && threatened) {
                    value -= 0.65f;
                }
                return value;
            };
            score += development * (quality(0) - quality(1));
        }
        return score;
    }
};

struct SearchTrace {
    long long openingUs;
    long long opponentUs;
    long long finalUs;
    size_t replies;
};

class Search {
public:
    explicit Search(const Board& board) : board(board) {}

    Move choose(SearchTrace& trace) {
        const auto start = Clock::now();
        const vector<Move> own = search(0, {Move{}}, start + chrono::milliseconds(8));
        const auto openingEnd = Clock::now();
        const vector<Move> opponent =
            search(1, {Move{}, own.front()}, start + chrono::milliseconds(18));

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
                if (replies.size() == 7) {
                    break;
                }
            }
        }
        const auto opponentEnd = Clock::now();
        Move move = search(0, replies, start + chrono::milliseconds(40), own.front()).front();
        const auto finalEnd = Clock::now();
        trace = {
            chrono::duration_cast<chrono::microseconds>(openingEnd - start).count(),
            chrono::duration_cast<chrono::microseconds>(opponentEnd - openingEnd).count(),
            chrono::duration_cast<chrono::microseconds>(finalEnd - opponentEnd).count(),
            replies.size()
        };
        return move;
    }

private:
    using Clock = chrono::steady_clock;
    static constexpr int BEAM_WIDTH = 12;
    const Board& board;
    mt19937 random{0x0dc2026};

    vector<Move> search(int player, const vector<Move>& replies, Clock::time_point deadline,
                        Move initial = Move{}) {
        auto score = [&](const Move& move) {
            float total = 0.0f;
            float lowest = 1e9f;
            for (const Move& reply : replies) {
                float value = player == 0 ? board.evaluate(move, reply)
                                          : -board.evaluate(reply, move);
                total += value;
                lowest = min(lowest, value);
            }
            return 0.74f * total / static_cast<float>(replies.size()) + 0.26f * lowest;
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
                probe.targets[0] = target;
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
            for (size_t index = 0; index < min<size_t>(16, targetValues.size()); ++index) {
                targets.push_back(targetValues[index].second);
            }

            if (static_cast<int>(targets.size()) >= UNIT_BUDGET) {
                Move diverse;
                for (int slot = 0; slot < UNIT_BUDGET; ++slot) {
                    diverse.targets[slot] = targets[slot];
                }
                consider(diverse);
                for (int source : sources) {
                    Move ds = diverse;
                    ds.spread = source;
                    consider(ds);
                }
            }

            const Move bestAssignments = best.front().second;
            for (int source : sources) {
                Move move = bestAssignments;
                move.spread = source;
                consider(move);
            }

            for (int pass = 0; pass < 15 && Clock::now() < deadline; ++pass) {
                vector<pair<float, Move>> parents = best;
                int parentCount = min(4, static_cast<int>(parents.size()));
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
                if (pass >= 5 && best.front().second == parents.front().second &&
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

void logTurn(const Board& board, const Move& move, const SearchTrace& trace) {
    int ours = 0;
    int theirs = 0;
    for (int index = 0; index < board.size; ++index) {
        const auto& units = board.planets[index].units;
        ours += units[0] > units[1];
        theirs += units[1] > units[0];
    }
    const auto& t = move.targets;
    std::fprintf(stderr,
        "checkpoint turn=%d planets=%d ours=%d theirs=%d reachable=%zu "
        "targets=%d,%d,%d,%d,%d spread=%d replies=%zu opening_us=%lld opponent_us=%lld final_us=%lld\n",
        board.turn + 1, board.size, ours, theirs, board.reachable[0].size(),
        t[0], t[1], t[2], t[3], t[4], move.spread, trace.replies,
        trace.openingUs, trace.opponentUs, trace.finalUs);
}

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

    while (board.readTurn()) {
        SearchTrace trace;
        Move move = Search(board).choose(trace);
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
        for (int& target : move.targets) {
            if (target < 0) target = fallback;
        }
        logTurn(board, move, trace);
        for (int target : move.targets) cout << target << '\n';
        if (move.spread >= 0) {
            cout << move.spread << '\n';
        } else {
            cout << "NONE\n";
        }
        cout.flush();
        ++board.turn;
    }
}
