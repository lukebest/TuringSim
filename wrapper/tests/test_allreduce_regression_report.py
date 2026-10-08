from report_allreduce_regression import render


def test_pending_full_run_is_not_claimed_complete():
    text = render({"status": "FAIL"}, {"full_alltoall": {}}, "testhash")
    assert "Pipeline status: **FAIL**" in text
    assert "full_alltoall | not run" in text


def test_report_keeps_numerical_scope_explicit():
    text = render({"status": "PASS"}, {}, "testhash")
    assert "does not repeat the expensive instrumented replay" in text
    assert "numerically execute the full neural network" in text
    assert "divisible equal-size chunks" in text
