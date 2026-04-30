# Trust-Aware Task Scheduling in Fog Computing

A discrete-event simulation of a **trust-based online task scheduler** for Fog nodes, written in C++17. Two scheduling policies are compared — High-FP-First (SJF variant) and Low-FP-First (LJF variant) — both guided by a dynamic trust model that adapts to each node's execution history.

---

## Why This Project Matters

Edge/Fog computing distributes workloads to geographically close nodes, reducing latency versus cloud offloading. But Fog nodes are heterogeneous and less reliable than centralised data centres, so **trust** becomes a first-class scheduling concern:

- A node that consistently executes tasks correctly earns higher trust, making it cheaper to use.
- A node that misses deadlines or fails tasks loses trust, raising its effective cost and lowering its scheduling priority.
- This feedback loop naturally steers workloads toward the most reliable nodes without any centralised authority.

This project implements and compares two scheduling heuristics within that trust framework, using Poisson-distributed arrivals to simulate realistic, bursty online workloads.

---

## Concepts

| Term | Meaning |
|------|---------|
| **Direct Trust (DT)** | Per user–node pair. Tracks how reliably node *m* has served user *u*. Updated after every task outcome. |
| **Shared Trust (ST)** | Per node. Average DT across all users — a global reputation score. |
| **Failure Probability (FP)** | Inherent unreliability of a task: `FP = 0.1 × exp(−f × exec_time)`. Shorter tasks have higher FP. |
| **Cost Ratio** | `(0.3·BR + BR·ST²) / ST`. Lower ratio → node is more cost-efficient at its current trust level. |
| **Relative Deadline K** | A task arriving at time *a* must finish by *a + K*. |

### Trust Update Rules

| Outcome | DT change |
|---------|-----------|
| Successful execution | `DT += (1 − DT) × 0.1` |
| Failed due to FP | `DT −= DT × 0.1` |
| Deadline missed | `DT −= DT × 0.2` |

ST is recomputed as the mean DT across all users after every update.

### Scheduling Policies

**Approach 1 — High-FP-First (SJF variant)**  
Tasks are sorted in _decreasing_ FP order before assignment. Since FP decreases with execution time, this is equivalent to shortest-job-first. Short tasks are dispatched first, minimising queuing delay and improving deadline hit rate.

**Approach 2 — Low-FP-First (LJF variant)**  
Tasks are sorted in _increasing_ FP order. Longer tasks are dispatched first. This serves as the comparison baseline to quantify the benefit of Approach 1.

In both approaches, free nodes are ranked by their current **cost ratio** (ascending) and matched to tasks in order — the most cost-efficient trustworthy node gets the highest-priority task.

---

## Project Structure

```
.
├── src/
│   ├── approach1.cpp    # Approach 1: High-FP-First scheduler
│   └── approach2.cpp    # Approach 2: Low-FP-First scheduler
├── docs/
│   └── Report.pdf       # Full project report
├── Makefile
└── README.md
```

---

## Build & Run

**Prerequisites:** `g++` with C++17 support (GCC ≥ 7).

```bash
# Build both binaries
make

# Run Approach 1
./bin/approach1

# Run Approach 2
./bin/approach2

# Build individually
make approach1
make approach2

# Remove build artefacts
make clean
```

To change simulation parameters, edit the constants near the top of the relevant source file:

```cpp
const int    K              = 5;    // relative deadline window
const int    U              = 5;    // number of users
const int    M              = 5;    // number of Fog nodes
const double BR             = 10.0; // brand constant
const int    TOTAL_TIME     = 200;  // simulation duration
double       failure_rate   = 0.2;  // task failure rate
double       exec_time_mean = 2.0;  // mean execution time (Poisson)
```

---

## Expected Output

Each run produces three sections.

### 1. Simulation Header

```
================================================================
  Trust-Aware Fog Scheduler  |  Approach 1: High-FP-First (SJF)
================================================================
  Users             : 5
  Fog Nodes         : 5
  Relative Deadline : K = 5 time units
  Simulation Time   : 200 time units
  Mean Exec Time    : 2 time units (Poisson)
  Failure Rate (f)  : 0.2
  Brand Constant    : 10
  Initial DT / ST   : 0.500 (uniform)
  Total Tasks Gen.  : 206
================================================================
```

### 2. Scheduling Log (one block per task assignment)

```
[T=   6]  Task  | Arrival=   6  Exec= 0  Deadline=  11  FP=0.100  User=U2
           Node  | N1  SharedTrust=0.5000  FinishTime=   6
           Trust | DT: 0.5000 -> 0.5500  |  ST: 0.5000 -> 0.5100
           Result| SUCCESS
```

Fields:
- `T` — current simulation clock tick when assignment is made
- `FP` — task's failure probability
- `SharedTrust` — node's ST value at the moment of assignment
- `DT` / `ST` — before and after values following the trust update
- `Result` — `SUCCESS`, `FAILED (FP)`, or `DEADLINE MISSED`

### 3. System Report & Final Trust Values

```
================================================================
  Fog System Report
================================================================
  Total Uptime       : 210.00 s
  Idle Time          : 140 s
  System Utilization : 65.00%
  --------------------------------------------------------------
  Total Tasks        : 190
  Deadline Misses    : 1  (0.5%)
  FP Failures        : 8  (4.2%)
  Net Execution Cost : 2126.81
================================================================

  Final Trust Values
  --------------------------------------------------------------

  Shared Trust (ST) per Node:
      Node0    Node1    Node2    Node3    Node4
     0.7235   0.7307   0.7278   0.7297   0.7266

  Direct Trust (DT) Matrix  [rows = Users, cols = Nodes]:
            Node0    Node1    Node2    Node3    Node4
  User0   0.6355   0.7343   0.7343   0.7343   0.6720
  User1   0.7688   0.7609   0.8574   0.7343   0.8063
  ...
```

Trust values converging above the initial 0.5 indicate that nodes are proving reliable over the simulation window.

---

## Key Observations

- **Approach 1 (HFP-First)** typically achieves a lower deadline-miss rate because shorter tasks finish well within their deadline window, keeping queues shallow.
- **Approach 2 (LFP-First)** tends to produce higher deadline-miss counts but may reduce the number of FP-related failures for long tasks that are given priority while nodes are idle.
- Both approaches drive ST values upward from the initial 0.5 as nodes accumulate successful executions, which in turn lowers their cost ratio and reinforces their selection.
- Arrival and execution times follow a **Poisson distribution**, so every run is stochastic — results vary between runs, which is realistic for online scheduling benchmarks.

