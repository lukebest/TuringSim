"""Scheduling-only tests: no tensor allocation or instruction generation."""

import networkx as nx
import pytest

from src.core_level.common.barrier_schedule import BarrierSchedule, Stage1Barrier
from src.core_level.common.graph import Node


def _op(node, uid):
    return Node(uid, node, "Linear", [], [], None)


def _row(uid, group=None):
    return {"uid": uid, "operation": "Linear" if group is None else "Barrier",
            "comm. group": "N/A" if group is None else repr(group)}


def test_gate_joins_all_branches_without_serializing_a_phase_or_changing_tensors():
    before = [_op(0, "left"), _op(0, "right"), _op(1, "fast")]
    after = [_op(0, "after"), _op(1, "after")]
    graph = nx.DiGraph()
    graph.add_nodes_from(before + after)
    graph.add_edges_from([(before[1], after[0]), (before[2], after[1])])
    original_edges = set(graph.edges)
    schedule = BarrierSchedule(graph, 2)
    schedule.add_node_rows(0, [_row("left"), _row("right"), _row("sync", [0, 1]),
                               _row("after")], {"left", "right", "after"})
    schedule.add_node_rows(1, [_row("fast"), _row("sync", [1, 0]), _row("after")],
                           {"fast", "after"})
    order = schedule.get_topological_order()
    gate, = [node for node in order if isinstance(node, Stage1Barrier)]
    assert gate.group == (0, 1)
    for node in after:
        assert set(before) <= nx.ancestors(schedule.graph, node)
    assert not nx.has_path(schedule.graph, before[0], before[1])
    assert not nx.has_path(schedule.graph, before[1], before[0])
    assert set(graph.edges) == original_edges and set(graph) == set(before + after)


@pytest.mark.parametrize("group,reason", [
    ("not a group", "nonempty integer"),
    ([], "nonempty integer"),
    ([0, 0], "duplicate participants"),
    ([0, 2], "outside configured"),
    ([-1, 0], "outside configured"),
    ([1], "declaring node"),
    ([False, 1], "nonempty integer"),
    ([0, 1.0], "nonempty integer"),
    ([0, "1"], "nonempty integer"),
    (0, "nonempty integer"),
])
def test_invalid_groups_fail_with_barrier_and_node_context(group, reason):
    schedule = BarrierSchedule(nx.DiGraph(), 2)
    with pytest.raises(ValueError, match=reason) as error:
        schedule.add_node_rows(0, [_row("decode0_sync", group)], set())
    assert "decode0_sync" in str(error.value) and "node_id=0" in str(error.value)


def test_malformed_group_literal_is_rejected():
    schedule = BarrierSchedule(nx.DiGraph(), 2)
    row = _row("sync", [0, 1])
    row["comm. group"] = "[0, 1"
    with pytest.raises(ValueError, match="invalid participant group"):
        schedule.add_node_rows(0, [row], set())


def test_missing_participant_or_inconsistent_group_is_rejected():
    schedule = BarrierSchedule(nx.DiGraph(), 3)
    schedule.add_node_rows(0, [_row("sync", [0, 1])], set())
    schedule.add_node_rows(1, [_row("sync", [1, 2])], set())
    with pytest.raises(ValueError, match="missing participant rows"):
        schedule.get_topological_order()


def test_repeated_occurrences_and_consecutive_overlapping_groups_stay_ordered():
    schedule = BarrierSchedule(nx.DiGraph(), 3)
    for node in range(3):
        rows = [_row("sync", [0, 1, 2]), _row("sync", [2, 1, 0])]
        if node in {0, 1}:
            rows += [_row("subgroup", [0, 1])]
        schedule.add_node_rows(node, rows, set())
    order = schedule.get_topological_order()
    assert [(event.uid, event.occurrence) for event in order] == [
        ("sync", 0), ("sync", 1), ("subgroup", 0),
    ]


def test_occurrence_count_mismatch_is_rejected():
    schedule = BarrierSchedule(nx.DiGraph(), 2)
    schedule.add_node_rows(0, [_row("sync", [0, 1])] * 2, set())
    schedule.add_node_rows(1, [_row("sync", [0, 1])], set())
    with pytest.raises(ValueError, match="occurrence=1.*missing participant"):
        schedule.get_topological_order()


def test_same_uid_in_disjoint_groups_is_not_merged():
    schedule = BarrierSchedule(nx.DiGraph(), 4)
    for node in range(4):
        group = [0, 1] if node < 2 else [2, 3]
        schedule.add_node_rows(node, [_row("sync", group)], set())
    order = schedule.get_topological_order()
    assert {event.group for event in order} == {(0, 1), (2, 3)}
    assert not list(schedule.graph.edges)


@pytest.mark.parametrize("conflict", ["tensor", "barrier_order"])
def test_incompatible_phase_order_is_rejected_instead_of_emitting_a_deadlock(conflict):
    before, after = _op(0, "before"), _op(0, "after")
    graph = nx.DiGraph()
    graph.add_nodes_from([before, after])
    if conflict == "tensor":
        graph.add_edge(after, before)
    schedule = BarrierSchedule(graph, 2)
    schedule.add_node_rows(0, [_row("before"), _row("first", [0, 1]),
                               _row("second", [0, 1]), _row("after")],
                           {"before", "after"})
    other = ["first", "second"] if conflict == "tensor" else ["second", "first"]
    schedule.add_node_rows(1, [_row(uid, [0, 1]) for uid in other], set())
    with pytest.raises(ValueError, match="dependency cycle") as error:
        schedule.get_topological_order()
    assert "Barrier" in str(error.value)


def test_registered_operation_missing_from_graph_is_rejected():
    schedule = BarrierSchedule(nx.DiGraph(), 1)
    with pytest.raises(ValueError, match="missing from tensor graph"):
        schedule.add_node_rows(0, [_row("missing")], {"missing"})
