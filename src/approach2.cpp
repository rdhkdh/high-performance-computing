/**
 * Trust-Aware Fog Computing Scheduler — Approach 2: Low-FP-First
 *
 * Scheduling policy: tasks with the lowest failure probability (FP) are
 * dispatched first. Since FP = 0.1 * exp(-f * exec_time), lower FP implies
 * longer expected execution time — making this a trust-weighted variant of
 * Longest Job First (LJF).
 *
 * This acts as the baseline / comparison approach against Approach 1.
 * By prioritising longer tasks, nodes are kept busy longer per assignment,
 * which may lower deadline-miss rates for short tasks but increases the risk
 * of individual task deadline violations for the longer ones.
 *
 * Node selection: identical to Approach 1 — lowest cost-to-trust ratio first.
 *
 * Configurable parameters are the constants at the top of this file.
 */

#include <bits/stdc++.h>
using namespace std;

// ─── Simulation Parameters ───────────────────────────────────────────────────
const int    K              = 5;    // relative deadline window (time units)
const int    U              = 5;    // number of users
const int    M              = 5;    // number of Fog nodes
const double BR             = 10.0; // brand constant (cost base multiplier)
const int    TOTAL_TIME     = 200;  // simulation duration (time units)
double       failure_rate   = 0.2;  // task failure rate parameter
double       exec_time_mean = 2.0;  // mean execution time for Poisson distribution

// ─── Global Simulation State ─────────────────────────────────────────────────
int    GLOBAL_CLOCK     = 0;
int    idle_time        = 0;
int    late_tasks       = 0;
int    total_tasks      = 0;
int    failed_due_to_fp = 0;
double total_cost       = 0.0;

vector<vector<double>> DT(U, vector<double>(M, 0.5)); // direct trust  [U x M]
vector<double>         ST(M, 0.5);                    // shared trust  [M]

// ─── Data Structures ─────────────────────────────────────────────────────────
struct User { int id; };

struct Task {
    int    arrival;
    int    execution_time;
    int    deadline;
    double failure_probability;
    User*  owner;
};

struct Node {
    int   id;
    bool  busy;
    int   finish_time;
    Task* assigned_task;
};

queue<Task> central_queue;

// ─── Core Trust & Cost Functions ─────────────────────────────────────────────
void update_ST(int node_idx) {
    double sum = 0;
    for (int i = 0; i < U; i++) sum += DT[i][node_idx];
    ST[node_idx] = sum / U;
}

// Lower ratio = more cost-efficient node at current trust level
double calculate_cost_ratio(int m) {
    double C = (0.3 * BR) + (BR * ST[m] * ST[m]);
    return C / ST[m];
}

// Approach 2: lowest FP first (≡ longest expected job first)
bool compare_by_fp(const Task& a, const Task& b) {
    return a.failure_probability < b.failure_probability;
}

int random_int(int lo, int hi) {
    static random_device rd;
    static mt19937 gen(rd());
    return uniform_int_distribution<int>(lo, hi)(gen);
}

// Returns 1 (success) or 0 (failure) sampled from task's failure probability
int sample_outcome(double fp) {
    static random_device rd;
    static mt19937 gen(rd());
    return (uniform_real_distribution<double>(0.0, 1.0)(gen) < fp) ? 0 : 1;
}

// ─── Task Generation ─────────────────────────────────────────────────────────
void generate_tasks(vector<User>& users) {
    default_random_engine gen(time(nullptr));
    poisson_distribution<int> arrival_dist(3.0);
    poisson_distribution<int> exec_dist(exec_time_mean);

    int t = 0;
    while (t < TOTAL_TIME) {
        int freq = random_int(1, U);
        int at   = t + arrival_dist(gen);
        for (int i = 0; i < freq; i++) {
            Task task;
            task.arrival             = at;
            task.execution_time      = exec_dist(gen);
            task.deadline            = at + K;
            task.failure_probability = 0.1 * exp(-failure_rate * task.execution_time);
            task.owner               = &users[rand() % U];
            central_queue.push(task);
        }
        t = at;
    }
}

// ─── Scheduler ───────────────────────────────────────────────────────────────
void assign_nodes(vector<Node>& nodes) {
    vector<Task> current, pending, arrived;

    while (GLOBAL_CLOCK < TOTAL_TIME + (int)(5 * exec_time_mean)) {
        if (!central_queue.empty()) {
            // Release nodes that have finished their current task
            for (int i = 0; i < M; i++)
                if (GLOBAL_CLOCK >= nodes[i].finish_time) nodes[i].busy = false;

            current = pending;
            pending.clear();

            // Collect all tasks of the earliest arrival time batch
            int a = central_queue.front().arrival;
            if (a <= GLOBAL_CLOCK) {
                while (!central_queue.empty() && central_queue.front().arrival == a) {
                    arrived.push_back(central_queue.front());
                    central_queue.pop();
                }
            } else {
                idle_time++;
                GLOBAL_CLOCK++;
                continue;
            }

            // Sort arrived tasks: lowest FP first
            sort(arrived.begin(), arrived.end(), compare_by_fp);
            for (auto& t : arrived) current.push_back(t);
            arrived.clear();

            // Rank free nodes by cost ratio (ascending = cheapest first)
            vector<pair<double, int>> free_nodes;
            for (int i = 0; i < M; i++)
                if (!nodes[i].busy)
                    free_nodes.push_back({calculate_cost_ratio(i), i});
            sort(free_nodes.begin(), free_nodes.end());

            // Match tasks to nodes and update trust
            int assigned = 0;
            int pairs    = (int)min(current.size(), free_nodes.size());
            for (int j = 0; j < pairs; j++) {
                int nid = free_nodes[j].second;
                int uid = current[j].owner->id;

                nodes[nid].assigned_task = &current[j];
                nodes[nid].finish_time   = GLOBAL_CLOCK + current[j].execution_time;
                nodes[nid].busy          = true;

                double C   = (0.3 * BR) + (BR * ST[nid] * ST[nid]);
                total_cost += C * current[j].execution_time;

                double old_dt = DT[uid][nid];
                double old_st = ST[nid];
                string result;

                if (nodes[nid].finish_time <= current[j].deadline) {
                    if (sample_outcome(current[j].failure_probability) == 1) {
                        result = "SUCCESS";
                        DT[uid][nid] = min(DT[uid][nid] + (1 - DT[uid][nid]) * 0.1, 1.0);
                    } else {
                        result = "FAILED (FP)";
                        DT[uid][nid] = max(DT[uid][nid] - DT[uid][nid] * 0.1, 0.0);
                        failed_due_to_fp++;
                    }
                } else {
                    result = "DEADLINE MISSED";
                    DT[uid][nid] = max(DT[uid][nid] - DT[uid][nid] * 0.2, 0.0);
                    late_tasks++;
                }
                update_ST(nid);

                cout << "[T=" << setw(4) << GLOBAL_CLOCK << "]"
                     << "  Task  | Arrival=" << setw(4) << current[j].arrival
                     << "  Exec=" << setw(2) << current[j].execution_time
                     << "  Deadline=" << setw(4) << current[j].deadline
                     << "  FP=" << fixed << setprecision(3) << current[j].failure_probability
                     << "  User=U" << uid << "\n";
                cout << "           Node  | N" << nid
                     << "  SharedTrust=" << fixed << setprecision(4) << old_st
                     << "  FinishTime=" << setw(4) << nodes[nid].finish_time << "\n";
                cout << "           Trust | DT: " << fixed << setprecision(4) << old_dt
                     << " -> " << DT[uid][nid]
                     << "  |  ST: " << old_st << " -> " << ST[nid] << "\n";
                cout << "           Result| " << result << "\n\n";

                assigned++;
            }

            // Carry over tasks that could not be assigned this round
            for (int k = assigned; k < (int)current.size(); k++)
                pending.push_back(current[k]);
            current.clear();
        }

        GLOBAL_CLOCK++;
    }
}

// ─── Main ────────────────────────────────────────────────────────────────────
int main() {
    srand(time(nullptr));

    vector<User> users(U);
    for (int i = 0; i < U; i++) users[i].id = i;

    vector<Node> nodes(M);
    for (int i = 0; i < M; i++) { nodes[i] = {i, false, 0, nullptr}; }

    generate_tasks(users);
    total_tasks = (int)central_queue.size();

    // Simulation Header
    cout << "\n================================================================\n";
    cout << "  Trust-Aware Fog Scheduler  |  Approach 2: Low-FP-First (LJF)\n";
    cout << "================================================================\n";
    cout << "  Users             : " << U << "\n";
    cout << "  Fog Nodes         : " << M << "\n";
    cout << "  Relative Deadline : K = " << K << " time units\n";
    cout << "  Simulation Time   : " << TOTAL_TIME << " time units\n";
    cout << "  Mean Exec Time    : " << exec_time_mean << " time units (Poisson)\n";
    cout << "  Failure Rate (f)  : " << failure_rate << "\n";
    cout << "  Brand Constant    : " << BR << "\n";
    cout << "  Initial DT / ST   : 0.500 (uniform)\n";
    cout << "  Total Tasks Gen.  : " << total_tasks << "\n";
    cout << "================================================================\n\n";
    cout << "  Scheduling Log\n";
    cout << "  --------------------------------------------------------------\n\n";

    assign_nodes(nodes);

    // System Report
    double uptime      = TOTAL_TIME + 5.0 * exec_time_mean;
    double utilization = double((2 * TOTAL_TIME - idle_time) * 100) / double(2 * TOTAL_TIME);
    double miss_pct    = total_tasks > 0 ? 100.0 * late_tasks / total_tasks : 0.0;
    double fp_pct      = total_tasks > 0 ? 100.0 * failed_due_to_fp / total_tasks : 0.0;

    cout << "\n================================================================\n";
    cout << "  Fog System Report\n";
    cout << "================================================================\n";
    cout << fixed << setprecision(2);
    cout << "  Total Uptime       : " << uptime    << " s\n";
    cout << "  Idle Time          : " << idle_time << " s\n";
    cout << "  System Utilization : " << utilization << "%\n";
    cout << "  --------------------------------------------------------------\n";
    cout << "  Total Tasks        : " << total_tasks << "\n";
    cout << "  Deadline Misses    : " << late_tasks        << "  ("
         << setprecision(1) << miss_pct << "%)\n";
    cout << "  FP Failures        : " << failed_due_to_fp  << "  ("
         << fp_pct << "%)\n";
    cout << setprecision(2);
    cout << "  Net Execution Cost : " << total_cost << "\n";
    cout << "================================================================\n\n";

    // Trust Values
    cout << "  Final Trust Values\n";
    cout << "  --------------------------------------------------------------\n\n";
    cout << "  Shared Trust (ST) per Node:\n  ";
    for (int j = 0; j < M; j++) cout << setw(9) << ("Node" + to_string(j));
    cout << "\n  ";
    for (int j = 0; j < M; j++) cout << fixed << setprecision(4) << setw(9) << ST[j];
    cout << "\n\n";

    cout << "  Direct Trust (DT) Matrix  [rows = Users, cols = Nodes]:\n";
    cout << "        ";
    for (int j = 0; j < M; j++) cout << setw(9) << ("Node" + to_string(j));
    cout << "\n";
    for (int i = 0; i < U; i++) {
        cout << "  User" << i;
        for (int j = 0; j < M; j++) cout << fixed << setprecision(4) << setw(9) << DT[i][j];
        cout << "\n";
    }
    cout << "\n================================================================\n";

    return 0;
}
