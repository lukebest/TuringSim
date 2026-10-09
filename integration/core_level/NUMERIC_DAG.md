# Numeric dependency IDs (version 1)

`trace_schedule.py --numeric_ids` supports `bytes_per_packet=0`. The wrapper
selects it automatically for that path. Other paths retain the named format.
TraceProtocol accepts both formats; no engine/routing/arbitration changes are
required. Existing named DAGs remain valid.

```text
DAG_IDS 1
OP original_name COMPUTE 4
OP another_name COMM 0 1
DEPID 1 0
```

IDs are zero-based **OP record positions**, not instruction IDs. `DEPID` has the
same semantics as `DEP`, but its target and predecessors are integer positions.
The header must precede every OP/dependency record; comments may precede it.
Forward references, repeated dependency records, duplicate edges, and empty
predecessor lists retain their existing semantics. Mixed DEP/DEPID formats,
unknown versions, malformed integers, and out-of-range references are rejected.
Operation names remain exact output/diagnostic labels, not identity keys in the
numeric format. Numeric identity does not require label uniqueness; the adapter
still generates unique labels. The named reader still rejects duplicate UIDs.

The adapter counts emitted regular operations during its metadata scan, then
assigns their dense IDs in the unchanged core/file emission order. Shared gates
occupy the final ID range, using their existing gate sequence numbers. Dropped
instructions inherit their predecessors; multicast instructions map to all their
emitted packet operations. A name-to-ID dictionary is retained only for the
current core. Gate contributions are translated before being externally merged,
so the final gate merge does not need all cores' dictionaries in RAM.

Names and predecessor order are retained, including the original lexical
predecessor order. OP order, gate identity, endpoints, duration, and edge
multiplicity are unchanged. TraceProtocol therefore constructs the same CSR
and produces the same output files without allocating its model-wide UID map.
It still retains names for output, 64-bit offsets, insertion cursors, operation
records, and packet-to-operation IDs. Numeric input does not implement binary
CSR, disk-backed names, cursor reuse, or packet recycling.
