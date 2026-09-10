# WSE Workload Generator × NoC Simulator — Integration

This project integrates two existing tools to answer one question: **what does a real AI workload's communication cost on a wafer-scale interconnect?** An AI model plus a parallelism strategy is turned into a communication workload by the WSE workload generator, and that workload is then simulated on a wafer-shaped Network-on-Chip by the NoC simulator — replacing the simulator's synthetic traffic patterns with real, dependency-ordered traffic. This makes it possible to compare, for example, different collective-communication strategies (`alltoall` vs `multicast`) in terms of network latency, deflections, and channel load.

## The NoC simulator (`noc-simulator/`)

A cycle-accurate, **bufferless, deflection-based** Network-on-Chip simulator written in C++17. There are no router buffers: every packet moves one hop per cycle, and contention for an output link is resolved by *deflecting* losing packets onto non-minimal paths. Network behavior under congestion therefore emerges from deflection counts rather than queueing delays. Topology, routing algorithm, arbiter, and traffic are all declared in a config file; outputs are per-run statistics, heatmaps, and animations. See `noc-simulator/CONTEXT.md` for the code-verified reference.

## The WSE workload generator (`wse-workload-generator/`)

A Python tool that simulates how LLM workloads (e.g. DeepSeekv3 decode) map onto Wafer-Scale Engine systems. Given a model config and a system config (node grid, core grid, parallelism strategy), it produces node-level workload CSVs (FLOPs, HBM traffic, network data per collective) and per-core instruction traces. The traces are deliberately **untimed** — they carry dependency ordering, not cycles. See `wse-workload-generator/CONTEXT.md` for the code-verified reference.

## The integration (`integration/`)

New glue code — developed here, with no changes to either tool: a topology mapper (WSE system → NoC graph file) and adapters that translate the generator's collectives into unicast packet flows expressed as a dependency DAG. The NoC simulator consumes the DAG through a new, additive protocol that fires operations on runtime delivery events (closed-loop), so all network latencies emerge from the simulation itself.
