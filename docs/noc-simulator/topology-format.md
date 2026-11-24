# Topology format (version 2)

A topology file describes the routers (nodes) and the one-way links between them.
`Graph <file>` and `TileGraph <file> <n> <m>` read it; paths are relative to `--data`.

## Example

```
topology version=2 name=Wafer56
default node role=MeshCore
node id=0 x=0 y=0
node id=1 x=1 y=0 role=MeshMC
link from=0 to=1 direction=south
link from=1 to=0 direction=north
```

## Records

One record per line; every field is `key=value`. Empty lines and lines starting with `#` are ignored.

| Record | Meaning |
|--------|---------|
| `topology` | Header; must be the first record, exactly once |
| `default node` | Default for one node parameter |
| `default link` | Default for one link parameter |
| `node` | One node |
| `link` | One direction of a connection |

## `topology`

| Field | Required | Meaning |
|-------|----------|---------|
| `version` | yes | `2` |
| `name` | yes | Names the graph in output files |

## `default node`, `default link`

Each sets exactly one parameter (one line per parameter) and applies to every
`node` / `link` record, wherever it appears in the file. A record's own value
overrides it. Placement fields (`id`, `x`, `y`, `from`, `to`, `direction`)
cannot have defaults.

## `node`

| Field | Required | Values | Default | Meaning |
|-------|----------|--------|---------|---------|
| `id` | yes | `0..n-1`, each once | — | Node id |
| `x`, `y` | yes | integer ≥ 0 | — | Grid position |
| `role` | yes, here or as default | see [Roles](#roles) | — | Node type |
| `ejectionLatency` | no | integer ≥ 0 | 1 | Cycles from reaching this node (the destination) to delivery |
| `injectionPorts` | no | integer ≥ 0; 0 = unlimited | 0 | Packets that can enter the network here per cycle |
| `ejectionPorts` | no | integer ≥ 0; 0 = unlimited | 0 | Packets that can leave the network here per cycle |

The node count and grid size come from the nodes.

Packets over the injection limit wait in the queue. A packet reaching its
destination when every ejection port is taken stays in the network, is routed
out again, and counts as one deflection.

### Roles

| Role | Traffic endpoint | Can U-turn |
|------|------------------|------------|
| `MeshCore` | core | yes |
| `MeshMC` | memory controller | yes |
| `Core` | core | no |
| `MemoryController` | memory controller | no |
| `UTurnRouter` | — | yes |
| `LargeRouter`, `LargeRouterLeft`, `LargeRouterRight`, `SmallRouter`, `UB`, `Dummy` | — | no |

## `link`

| Field | Required | Values | Default | Meaning |
|-------|----------|--------|---------|---------|
| `from`, `to` | yes | node ids | — | Endpoints |
| `direction` | yes | `east`, `north`, `west`, `south` | — | Output port at `from`; at most one link per port |
| `latency` | no | integer ≥ 1 | 1 | Cycles to cross the link |

A link carries one packet per cycle. Each direction is its own `link` record;
`DijkstraRouting` needs both.

## Built-in graphs and tiling

| Source | Node defaults | Links |
|--------|---------------|-------|
| `Mesh <X> <Y>` | `MeshCore`, `ejectionLatency=0`, ports unlimited | latency 1; `east`/`west` along y, `north`/`south` along x |
| `StripedMesh <X> <Y>` | as `Mesh`, `MeshMC` where (x − y) mod 3 ≠ 1 | as `Mesh` |
| `TileGraph <file> <n> <m>` | copies every node's parameters to each tile | links between tiles get the file's `default link` values |

## Output copy

Each run writes the graph to the results folder in this format. Only values
different from the defaults are written; the most common role becomes
`default node role`.

## Old format

Files in the old `HeadLine`/`NodeLine`/`EdgeLine` format are rejected;
convert them with `scripts/convert_topology.py OLD NEW`.
