#include <bits/stdc++.h>
using namespace std;

#ifdef _WIN32
#define gc() getchar()
#else
#define gc() getchar_unlocked()
#endif

using ll = long long;

// ============================================================
// FAST INPUT
// ============================================================

inline int readint() {
    int x = 0;
    int c = gc();

    while (c != EOF && (c < '0' || c > '9'))
        c = gc();

    while (c >= '0' && c <= '9') {
        x = x * 10 + (c - '0');
        c = gc();
    }

    return x;
}

inline ll readll() {
    ll x = 0;
    int c = gc();

    while (c != EOF && (c < '0' || c > '9'))
        c = gc();

    while (c >= '0' && c <= '9') {
        x = x * 10 + (c - '0');
        c = gc();
    }

    return x;
}

// ============================================================
// GLOBALS
// ============================================================

int N, M;

vector<ll> skill;
vector<vector<int>> adj;

// ============================================================
// GLOBAL BEST
// ============================================================

ll global_best = 0;
vector<int> global_solution;

// ============================================================
// DFS KERNEL SEARCH
// ============================================================

const int KERNEL_K = 24;

ll dfs_best;
int dfs_best_mask;

vector<ll> smallskill;
vector<int> conflict_mask;
vector<ll> suffix;
vector<int> kernel_nodes;

void dfs_kernel(int idx,
                int removed_mask,
                int taken_mask,
                ll curr_sum) {

    if (curr_sum + suffix[idx] <= dfs_best)
        return;

    if (idx == (int)kernel_nodes.size()) {

        if (curr_sum > dfs_best) {
            dfs_best = curr_sum;
            dfs_best_mask = taken_mask;
        }

        return;
    }

    if (removed_mask & (1 << idx)) {

        dfs_kernel(idx + 1,
                   removed_mask,
                   taken_mask,
                   curr_sum);

        return;
    }

    // TAKE FIRST

    dfs_kernel(idx + 1,
               removed_mask | conflict_mask[idx],
               taken_mask | (1 << idx),
               curr_sum + smallskill[idx]);

    // SKIP

    dfs_kernel(idx + 1,
               removed_mask,
               taken_mask,
               curr_sum);
}

vector<int> build_kernel_solution(mt19937& rng, bool noisy) {

    vector<pair<double,int>> order;
    order.reserve(N);

    uniform_real_distribution<double> noise(0.95, 1.05);

    for (int i = 1; i <= N; i++) {

        double score =
            (double)skill[i] /
            (adj[i].size() + 1);

        if (noisy)
            score *= noise(rng);

        order.push_back({score, i});
    }

    sort(order.rbegin(), order.rend());

    int K = min(KERNEL_K, N);

    kernel_nodes.clear();

    for (int i = 0; i < K; i++)
        kernel_nodes.push_back(order[i].second);

    vector<int> pos(N + 1, -1);

    for (int i = 0; i < K; i++)
        pos[kernel_nodes[i]] = i;

    smallskill.assign(K, 0);
    conflict_mask.assign(K, 0);

    for (int i = 0; i < K; i++) {

        int u = kernel_nodes[i];

        smallskill[i] = skill[u];

        conflict_mask[i] |= (1 << i);

        for (auto v : adj[u]) {

            if (pos[v] != -1)
                conflict_mask[i] |= (1 << pos[v]);
        }
    }

    vector<int> idxs(K);
    iota(idxs.begin(), idxs.end(), 0);

    sort(idxs.begin(), idxs.end(),
         [&](int a, int b) {
            return smallskill[a] > smallskill[b];
         });

    vector<ll> newskill(K);
    vector<int> newmask(K);
    vector<int> reordered(K);

    for (int i = 0; i < K; i++) {

        newskill[i] = smallskill[idxs[i]];
        reordered[i] = kernel_nodes[idxs[i]];
    }

    for (int i = 0; i < K; i++) {

        int mask = 0;

        for (int j = 0; j < K; j++) {

            if (conflict_mask[idxs[i]] & (1 << idxs[j]))
                mask |= (1 << j);
        }

        newmask[i] = mask;
    }

    smallskill = newskill;
    conflict_mask = newmask;
    kernel_nodes = reordered;

    suffix.assign(K + 1, 0);

    for (int i = K - 1; i >= 0; i--)
        suffix[i] = suffix[i + 1] + smallskill[i];

    dfs_best = 0;
    dfs_best_mask = 0;

    dfs_kernel(0, 0, 0, 0);

    vector<bool> blocked(N + 1, false);
    vector<int> solution;

    for (int i = 0; i < K; i++) {

        if (dfs_best_mask & (1 << i)) {

            int node = kernel_nodes[i];

            solution.push_back(node);

            blocked[node] = true;

            for (auto nb : adj[node])
                blocked[nb] = true;
        }
    }

    // GREEDY EXTENSION

    vector<pair<ll,int>> rest;

    for (int i = 1; i <= N; i++) {

        if (!blocked[i])
            rest.push_back({skill[i], i});
    }

    sort(rest.rbegin(), rest.rend());

    for (auto [s, u] : rest) {

        if (!blocked[u]) {

            solution.push_back(u);

            blocked[u] = true;

            for (auto nb : adj[u])
                blocked[nb] = true;
        }
    }

    return solution;
}

// ============================================================
// LOCAL SEARCH
// ============================================================

pair<ll, vector<int>> local_search(vector<int> init_set,
                                   double time_limit_sec,
                                   chrono::steady_clock::time_point start_time)
{

    mt19937 rng(chrono::steady_clock::now().time_since_epoch().count());

    vector<bool> in_set(N + 1, false);
    vector<int> neighbor_count(N + 1, 0);

    ll cur_weight = 0;

    for (int u : init_set) {

        in_set[u] = true;
        cur_weight += skill[u];

        for (int v : adj[u])
            neighbor_count[v]++;
    }

    ll best_weight = cur_weight;
    vector<int> best_set = init_set;

    auto snapshot_best = [&]() {

        if (cur_weight > best_weight) {

            best_weight = cur_weight;

            best_set.clear();

            for (int i = 1; i <= N; i++) {

                if (in_set[i])
                    best_set.push_back(i);
            }
        }
    };

    auto add_node = [&](int v) {

        in_set[v] = true;
        cur_weight += skill[v];

        for (auto nb : adj[v])
            neighbor_count[nb]++;
    };

    auto remove_node = [&](int v) {

        in_set[v] = false;
        cur_weight -= skill[v];

        for (auto nb : adj[v])
            neighbor_count[nb]--;
    };

    vector<int> nodes(N);

    for (int i = 0; i < N; i++)
        nodes[i] = i + 1;

    int iter = 0;

    while (true) {

        bool improved = false;

        shuffle(nodes.begin(), nodes.end(), rng);

        for (int v : nodes) {

            if (!in_set[v] && neighbor_count[v] == 0) {

                add_node(v);
                improved = true;
                snapshot_best();
                continue;
            }

            if (in_set[v]) {

                for (auto cand : adj[v]) {

                    if (in_set[cand])
                        continue;

                    if (skill[cand] <= skill[v])
                        continue;

                    remove_node(v);

                    if (neighbor_count[cand] == 0) {

                        add_node(cand);

                        improved = true;
                        snapshot_best();

                        goto next_iteration;
                    }

                    add_node(v);
                }
            }

            next_iteration:;

            if (++iter % 1000 == 0) {

                double elapsed = chrono::duration<double>(
                    chrono::steady_clock::now() - start_time).count();

                if (elapsed >= time_limit_sec)
                    return {best_weight, best_set};
            }
        }

        if (!improved)
            break;

        double elapsed = chrono::duration<double>(
            chrono::steady_clock::now() - start_time).count();

        if (elapsed >= time_limit_sec)
            break;
    }

    return {best_weight, best_set};
}

// ============================================================
// MAIN
// ============================================================

int main() {

    ios::sync_with_stdio(false);
    cin.tie(0);

    N = readint();
    M = readint();

    skill.assign(N + 1, 0);
    adj.assign(N + 1, {});

    for (int i = 1; i <= N; i++)
        skill[i] = readll();

    for (int i = 0; i < M; i++) {

        int u = readint();
        int v = readint();

        adj[u].push_back(v);
        adj[v].push_back(u);
    }

    mt19937 rng(chrono::steady_clock::now().time_since_epoch().count());

    auto start = chrono::steady_clock::now();

    // ========================================================
    // INITIAL HYBRID SOLUTION
    // ========================================================

    vector<int> initial_solution =
        build_kernel_solution(rng, false);

    auto best = local_search(initial_solution,
                             290.0,
                             start);

    // ========================================================
    // RANDOMIZED RESTARTS
    // ========================================================

    while (true) {

        double elapsed = chrono::duration<double>(
            chrono::steady_clock::now() - start).count();

        if (elapsed > 285.0)
            break;

        vector<int> candidate =
            build_kernel_solution(rng, true);

        auto improved = local_search(candidate,
                                     10.0,
                                     chrono::steady_clock::now());

        if (improved.first > best.first)
            best = improved;
    }

    sort(best.second.begin(), best.second.end());

    cout << best.first << '\n';

    for (int i = 0; i < (int)best.second.size(); i++) {

        cout << best.second[i];

        if (i + 1 < (int)best.second.size())
            cout << ' ';
    }

    cout << '\n';

    set<int> chosen(best.second.begin(),
                best.second.end());

    for(auto u : best.second){
    
        for(auto v : adj[u]){
        
            if(chosen.count(v)){
            
                cerr << "INVALID SOLUTION\n";
            
                cerr << u << " conflicts with "
                     << v << "\n";
            }
        }
    }
    
    return 0;
}
