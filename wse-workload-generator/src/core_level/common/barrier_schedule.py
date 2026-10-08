"""Stage-1 synchronization overlay; tensor edges remain unchanged.

Barriers are stats-only rows, absent from the tensor graph. CSV order locates
phase boundaries, not dependencies between ordinary operations. A shared gate
joins every selected operation in each participant's preceding phase and gates
every operation in its following phase. Storage scales with stage-1 operations,
not emitted instructions; discard the overlay after obtaining the traversal.
"""

import ast
from collections import defaultdict
from dataclasses import dataclass

import networkx as nx


@dataclass(frozen=True)
class Stage1Barrier:
    uid: str
    group: tuple[int, ...]
    occurrence: int


class BarrierSchedule:
    def __init__(self, tensor_graph, num_nodes):
        self.graph = tensor_graph.copy()
        self.num_nodes = num_nodes
        self.op_nodes = {(node.node_id, node.uid): node for node in tensor_graph}
        self.participants = {}

    def _group(self, row, node_id):
        context = f"Barrier {row['uid']} at node_id={node_id}"
        try:
            group = ast.literal_eval(row["comm. group"])
        except (ValueError, SyntaxError) as error:
            raise ValueError(f"{context}: invalid participant group") from error
        if (not isinstance(group, (list, tuple)) or not group
                or any(type(member) is not int for member in group)):
            raise ValueError(f"{context}: participant group must be nonempty integer node IDs")
        if len(group) != len(set(group)):
            raise ValueError(f"{context}: duplicate participants")
        if any(member < 0 or member >= self.num_nodes for member in group):
            raise ValueError(f"{context}: participant outside configured node range")
        if node_id not in group:
            raise ValueError(f"{context}: declaring node is not a participant")
        return tuple(sorted(group))

    def add_node_rows(self, node_id, rows, processable_uids):
        """Rows must already be filtered to the requested model layers.

        All cores in a participating node will eventually receive the gate.
        Include metadata operations in the overlay as well, so a consumer's
        tensor mapping cannot move across a declared synchronization boundary.
        """
        previous_gate = None
        phase_ops = []
        occurrences = defaultdict(int)
        for row in rows:
            uid = row["uid"]
            if row["operation"] == "Barrier":
                group = self._group(row, node_id)
                identity = uid, group
                event = Stage1Barrier(uid, group, occurrences[identity])
                occurrences[identity] += 1
                self.participants.setdefault(event, set()).add(node_id)
                self.graph.add_node(event)
                self.graph.add_edges_from((op, event) for op in phase_ops)
                if previous_gate is not None:
                    # Empty phases and consecutive/repeated barriers still
                    # have a strict order, including overlapping node groups.
                    self.graph.add_edge(previous_gate, event)
                phase_ops.clear()
                previous_gate = event
            elif uid in processable_uids:
                op = self.op_nodes.get((node_id, uid))
                if op is None:
                    raise ValueError(f"Operation {uid} at node_id={node_id} is missing from tensor graph")
                if previous_gate is not None:
                    self.graph.add_edge(previous_gate, op)
                phase_ops.append(op)

    def get_topological_order(self):
        for event, members in self.participants.items():
            if members != set(event.group):
                missing = sorted(set(event.group) - members)
                raise ValueError(
                    f"Barrier {event.uid} group={event.group} occurrence={event.occurrence}: "
                    f"missing participant rows at node IDs {missing} "
                    "(or inconsistent groups/occurrence counts)"
                )
        try:
            return list(nx.topological_sort(self.graph))
        except nx.NetworkXUnfeasible as error:
            cycle = nx.find_cycle(self.graph)
            context = []
            for node, _ in cycle[:8]:
                if isinstance(node, Stage1Barrier):
                    context.append(f"Barrier {node.uid} group={node.group} occurrence={node.occurrence}")
                else:
                    context.append(f"{node.uid} at node_id={node.node_id}")
            raise ValueError("Stage-1 barrier ordering creates a dependency cycle: "
                             + " -> ".join(context)) from error
