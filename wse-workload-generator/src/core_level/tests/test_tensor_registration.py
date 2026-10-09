"""Incremental discovery must equal the old registry snapshot difference."""
import logging
import random
import weakref

import pytest

from src.core_level.common.tensor import Tensor, TensorRegistry


class FakeTensor:
    def __init__(self, uid):
        self.uid = uid


@pytest.fixture(autouse=True)
def clean_registry():
    TensorRegistry.reset()
    yield
    TensorRegistry.reset()


def register(uid):
    TensorRegistry.register(FakeTensor(uid))


@pytest.mark.parametrize('initial,actions,cleanup', [
    ([], [], []),
    (['0:old'], [], []),
    (['0:old'], [('register', '0:new')], []),
    ([], [('register', '0:new'), ('drop', '0:new')], []),
    ([], [('register', '0:new'), ('drop', '0:new'), ('register', '0:new')], []),
    (['0:old'], [('drop', '0:old'), ('register', '0:old')], []),
    (['0:old'], [('drop', '0:missing'), ('register', '0:missing')], []),
    (['0:old'], [('register', '1:implicit_peer'), ('register', '0:private')], []),
    (['0:old'], [('register', '0:new'), ('register', '1:peer')], ['0:old', '0:new']),
])
def test_capture_matches_snapshot_difference(initial, actions, cleanup):
    for uid in initial:
        register(uid)
    before = set(TensorRegistry._registry)
    with TensorRegistry.track_registrations() as capture:
        for action, uid in actions:
            if action == 'register':
                register(uid)
            else:
                TensorRegistry.drop(uid)
    for uid in cleanup:
        TensorRegistry.drop(uid)
    expected = set(TensorRegistry._registry) - before
    assert capture.take_surviving() == expected
    assert not capture.created and not capture.existing_drops
    assert TensorRegistry._capture is None


def test_randomized_mutations_match_snapshot_difference():
    randomizer = random.Random(92371)
    names = [f'{node}:tensor_{number}' for node in range(3) for number in range(6)]
    for _ in range(200):
        TensorRegistry.reset()
        for uid in names:
            if randomizer.random() < .5:
                register(uid)
        before = set(TensorRegistry._registry)
        with TensorRegistry.track_registrations() as capture:
            for _ in range(40):
                uid = randomizer.choice(names)
                if randomizer.random() < .5:
                    TensorRegistry.drop(uid)
                elif not TensorRegistry.is_exist(uid):
                    register(uid)
        for uid in names:
            if randomizer.random() < .2:
                TensorRegistry.drop(uid)
        assert capture.take_surviving() == set(TensorRegistry._registry) - before


def test_node_drop_preserves_initial_name_membership():
    register('0:existing')
    register('1:existing')
    before = set(TensorRegistry._registry)
    with TensorRegistry.track_registrations() as capture:
        register('0:new')
        TensorRegistry.drop_node(0)
        register('0:existing')
        register('0:new')
    assert capture.take_surviving() == set(TensorRegistry._registry) - before == {'0:new'}


def test_existing_tensor_reuse_and_canary_are_unchanged(caplog):
    old = Tensor('0:old', [2, 4], 'fp16')
    with TensorRegistry.track_registrations() as capture:
        assert Tensor('0:old', [2, 4], 'fp16') is old
        TensorRegistry.drop('0:old')
        with caplog.at_level(logging.WARNING):
            replacement = Tensor('0:old', [2, 4], 'fp16')
        assert replacement is not old
    assert 'CANARY: tensor 0:old re-created after being dropped' in caplog.text
    assert capture.take_surviving() == set()


def test_duplicate_registration_does_not_record_failed_creation():
    register('0:old')
    with TensorRegistry.track_registrations() as capture:
        with pytest.raises(AssertionError, match='already registered'):
            register('0:old')
    assert capture.take_surviving() == set()


@pytest.mark.parametrize('phase', ['constructor', 'statistics'])
def test_exception_releases_tracking_and_preserves_original_error(phase):
    with pytest.raises(ValueError, match=phase):
        with TensorRegistry.track_registrations() as failed:
            register('0:temporary')
            raise ValueError(phase)
    assert TensorRegistry._capture is None
    assert not failed.created and not failed.existing_drops
    with pytest.raises(RuntimeError, match='did not complete'):
        failed.take_surviving()
    with TensorRegistry.track_registrations() as following:
        register('0:following')
    assert following.take_surviving() == {'0:following'}


def test_nested_capture_is_rejected_without_corrupting_outer():
    with TensorRegistry.track_registrations() as outer:
        register('0:first')
        with pytest.raises(RuntimeError, match='nested'):
            with TensorRegistry.track_registrations():
                pytest.fail('Nested capture should never start')
        register('0:second')
    assert outer.take_surviving() == {'0:first', '0:second'}
    with pytest.raises(RuntimeError, match='reused'):
        with outer:
            pytest.fail('Capture reuse should never start')


def test_reset_invalidates_capture_and_clears_all_state():
    with pytest.raises(RuntimeError, match='reset during'):
        with TensorRegistry.track_registrations() as capture:
            register('0:new')
            TensorRegistry.reset()
    assert TensorRegistry._capture is None
    assert not TensorRegistry._registry and not TensorRegistry._dropped
    assert not capture.created
    with pytest.raises(RuntimeError, match='did not complete'):
        capture.take_surviving()
    with TensorRegistry.track_registrations() as following:
        register('0:following')
    assert following.take_surviving() == {'0:following'}


def test_reset_does_not_mask_constructor_exception():
    with pytest.raises(ValueError, match='original'):
        with TensorRegistry.track_registrations():
            TensorRegistry.reset()
            raise ValueError('original')
    assert TensorRegistry._capture is None


def test_capture_never_retains_tensor_objects():
    with TensorRegistry.track_registrations() as capture:
        tensor = FakeTensor('0:new')
        reference = weakref.ref(tensor)
        TensorRegistry.register(tensor)
        TensorRegistry.drop(tensor.uid)
        del tensor
        assert reference() is None
    assert capture.take_surviving() == set()


def test_discovery_never_iterates_the_whole_registry():
    class NoScan(dict):
        def __iter__(self):
            raise AssertionError('Registry-wide iteration is forbidden')

        def keys(self):
            raise AssertionError('Registry-wide key copying is forbidden')

    TensorRegistry._registry = NoScan()
    for index in range(1000):
        register(f'0:old_{index}')
    with TensorRegistry.track_registrations() as capture:
        register('0:new')
        TensorRegistry.drop('0:old_0')
    assert capture.take_surviving() == {'0:new'}


def test_records_are_bounded_to_the_current_operation():
    for index in range(100):
        uid = f'0:op_{index}'
        with TensorRegistry.track_registrations() as capture:
            register(uid)
            assert capture.created == {uid}
        assert capture.take_surviving() == {uid}
        assert not capture.created and TensorRegistry._capture is None
