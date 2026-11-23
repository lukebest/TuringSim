# CollectiveProtocol

Runs a dependency graph of sends and adds, closed-loop: a transaction fires
when its dependencies are met during the simulation, so all latencies come from
the network.

## Config

```
CollectiveProtocol collectives/example.csv 4
Mesh 4 4
DijkstraRouting
MinimumAverageArbiter
numRepeats 1
NoOpGenerator
```

`CollectiveProtocol <file> <addCycles>`: `<file>` is relative to `--data`;
`<addCycles>` (≥ 0) is the duration of every add. Use with `NoOpGenerator`.

## File

CSV with a header line, then one transaction per line. Empty lines are ignored.

```
id, opid, nodes, flit, tags, dependencies
0, send, 0 1, 1, -, 
1, send, 0 4, 1, -, 0
2, add, 1, 1, -, 0
3, send, 1 5, 1, -, 2
```

| Field | Meaning |
|-------|---------|
| `id` | `0..n-1`, each once, in any order |
| `opid` | `send` or `add` |
| `nodes` | `send`: `<src> <dst>`, different nodes · `add`: `<node>`. Node ids of the graph. |
| `flit` | Required, ignored (every send is one packet) |
| `tags` | Required, ignored |
| `dependencies` | Space-separated ids, possibly empty; may name later lines |

## Transactions

A transaction runs at a node: a send at its source, an add at its node.

| Op | Fires | Completes |
|----|-------|-----------|
| `send a b` | Its packet is queued for injection at `a` | Its packet is delivered at `b` |
| `add n` | It starts at `n` | `addCycles` after it starts |

Adds at a node run one at a time, in order of (cycle ready, id); with
`addCycles` 0 an add completes when it fires, and its dependents fire in the
same cycle. Independent sends from a node can be queued in the same cycle.

## Local dependencies

A transaction may only depend on transactions at its own node or sending to
it. It fires once all its dependencies are met.

| Transaction | Depends on | Ready |
|-------------|-----------|-------|
| `b→c` | `a→b` | The cycle `a→b` completes |
| `a→c` | `a→b` | The cycle after `a→b` fires |
| `add n` | `x→n` | The cycle `x→n` completes |
| `add n` | `add n` | The cycle the add completes |
| `n→x` | `add n` | The cycle the add completes |

Rejected: `c→x` on `a→b`; `add n` on `n→x`; `x→n` on `add n`; `add m` on
`add n` (m ≠ n).

`a→c` waits a cycle after `a→b` so that sends from one node going out the same
way are queued one after the other instead of the later one being redirected.
This may change once packets can be forced to their preferred injection
direction.

## Validation

The file is checked before the run; the first problem stops the simulator with
its line number:

- missing header (first field must be `id`), or a line without 6 fields
- `id` not a non-negative integer, duplicated, or ids not covering `0..n-1`
- unknown `opid`; wrong number of nodes; node outside the graph; send to itself
- dependency not a non-negative integer, or naming an unknown id
- dependency that is not local (above)

## Deadlock detection

Dependency cycles are not checked when the file is loaded. If transactions are
left but no packet is in flight, no add is running and none is ready, the run
stops with `deadlock, <k> transactions can never fire, e.g.: <ids>`. Every
1 000 000 cycles a progress line is printed (completed, in flight, adding).

## Outputs

The standard `statistics_<runName>` and `heatmap_<runName>`, plus
`collective_timing_<runName>`, one line per transaction:

```
id op nodes fireCycle endCycle
0 send 0,1 0 2
2 add 1 2 6
```

| Column | Meaning |
|--------|---------|
| `nodes` | `src,dst` for a send, the node for an add |
| `fireCycle` | Send: cycle queued · add: cycle started |
| `endCycle` | Cycle completed |

`<runName>` is `CollectiveProtocol_<file stem>_<graph>_<routing>_<arbiter>`,
plus `_Repeat<k>` for repeats after the first.
