"""Storage-only trace streaming: exact bytes, resource bounds and failure safety."""

import json
from pathlib import Path
import subprocess
import sys
import tracemalloc

import pytest

from src.core_level.common import trace_writer as module
from src.core_level.common.trace_writer import StreamingTraceWriter, TraceOutput
from src.core_level.common.wafer import Wafer
from src.core_level.common.isa import InstructionSet


class Instructions:
    id = 'test_operation'

    def get_traces(self):
        return [
            InstructionSet.READ(0, 4096, 'read café', 0),
            InstructionSet.GEMM([1, 2, 3], 'gemm', 1, [0]),
            InstructionSet.WRITE(1, 128, 'write', 2, [1]),
            InstructionSet.ADD([1, 3], 'add', 3, [1, 2]),
            InstructionSet.COPY(0, 1, 64, 'copy', 4, [3]),
            InstructionSet.MULTICAST(0, [1, 2], 16, 'multicast', 5, [4]),
            InstructionSet.BARRIER('0123456789abcdef', 'trailing_barrier', 6),
        ]


def files(root):
    return {str(p.relative_to(root)): p.read_bytes() for p in root.rglob('core_*.csv')}


@pytest.mark.parametrize('handles,buffer', [(1, 1), (2, 17), (64, 65536)])
def test_streaming_is_byte_identical_to_memory(tmp_path, handles, buffer):
    memory = Wafer([1, 3], [1, 4])
    with TraceOutput(tmp_path/'stream', 'decode0', 3, 4,
                     max_open_files=handles, buffer_bytes=buffer) as output:
        stream = Wafer([1, 3], [1, 4], output.writer)
        for _ in range(10):
            for node in (2, 0, 1):
                for core in (1, 0, 2):  # Core 3 deliberately remains empty.
                    memory.get_core(node, core).add_instruction(Instructions())
                    stream.get_core(node, core).add_instruction(Instructions())
                    assert stream.get_core(node, core).traces == []
                    assert stream.get_core(node, core).next_id == memory.get_core(node, core).next_id
        assert not (tmp_path/'stream/traces').exists()
        for node in (1, 2, 0):
            stream.export_traces_for_node(node, 'decode0', str(output.staging/'decode'))
        assert output.writer.peak_open_files <= handles
        assert output.writer.emitted_count == 630
        with pytest.raises(RuntimeError, match='completed files'):
            stream.get_traces()
    memory.export_traces('decode0', str(tmp_path/'memory/traces/decode'))
    assert files(tmp_path/'stream/traces') == files(tmp_path/'memory/traces')
    assert len(files(tmp_path/'stream/traces')) == 12


def test_empty_tree_and_finalized_core_guards(tmp_path):
    with TraceOutput(tmp_path, 'decode0', 2, 3, max_open_files=1) as output:
        output.writer.finish_node(0, 3)
        output.writer.finish_node(1, 3)
        with pytest.raises(RuntimeError, match='finalized'):
            output.writer.write(0, 0, 'late instruction')
    assert len(files(tmp_path/'traces')) == 6
    assert all(not value for value in files(tmp_path/'traces').values())
    with pytest.raises(RuntimeError, match='closed'):
        output.writer.write(0, 0, 'late instruction')


@pytest.mark.parametrize('option,value', [('max_open_files', 0), ('max_open_files', True),
                                         ('buffer_bytes', 0), ('buffer_bytes', -1)])
def test_invalid_budgets_leave_no_staging(tmp_path, option, value):
    with pytest.raises(ValueError):
        TraceOutput(tmp_path, 'decode0', 1, 1, **{option:value})
    assert not list(tmp_path.glob('.traces-*'))


def test_success_replaces_old_tree_without_stale_files(tmp_path):
    (tmp_path/'traces').mkdir()
    (tmp_path/'traces/stale.csv').write_text('old')
    with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
        output.writer.write(0, 0, '0 BARRIER hash ;last')
        output.writer.finish_node(0, 1)
        assert (tmp_path/'traces/stale.csv').read_text() == 'old'
    assert not (tmp_path/'traces/stale.csv').exists()
    assert not list(tmp_path.glob('.traces-*'))


def test_mapping_exception_preserves_previous_tree(tmp_path):
    (tmp_path/'traces').mkdir()
    (tmp_path/'traces/old.csv').write_bytes(b'old completed output')
    with pytest.raises(ValueError, match='mapping failed'):
        with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
            output.writer.write(0, 0, 'partial')
            raise ValueError('mapping failed')
    assert (tmp_path/'traces/old.csv').read_bytes() == b'old completed output'
    assert not list(tmp_path.glob('.traces-*'))


def test_unfinished_writer_is_not_published(tmp_path):
    with pytest.raises(RuntimeError, match='unfinished'):
        with TraceOutput(tmp_path, 'decode0', 1, 2) as output:
            output.writer.write(0, 0, 'partial')
    assert not (tmp_path/'traces').exists()


def test_wrong_node_cannot_satisfy_completion_count(tmp_path):
    with pytest.raises(RuntimeError, match='unfinished'):
        with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
            output.writer.finish_node(1, 1)
    assert not (tmp_path/'traces').exists()


class FaultyHandle:
    def __init__(self, handle, fault):
        self.handle, self.fault = handle, fault

    def write(self, data):
        if self.fault == 'write':
            raise OSError('disk full')
        if self.fault == 'short':
            return len(data)-1
        return self.handle.write(data)

    def close(self):
        self.handle.close()
        if self.fault == 'close':
            raise OSError('flush failed')


@pytest.mark.parametrize('fault', ['write', 'short', 'close', 'open'])
def test_io_errors_never_publish(tmp_path, monkeypatch, fault):
    original = StreamingTraceWriter._open_file
    handles = []
    def broken(self, path, mode):
        if fault == 'open':
            raise PermissionError('permission denied')
        handle = original(self, path, mode)
        handles.append(handle)
        return FaultyHandle(handle, fault)
    monkeypatch.setattr(StreamingTraceWriter, '_open_file', broken)
    with pytest.raises(OSError):
        with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
            output.writer.write(0, 0, 'instruction')
            output.writer.finish_node(0, 1)
    assert not (tmp_path/'traces').exists()
    assert not list(tmp_path.glob('.traces-*'))
    assert all(handle.closed for handle in handles)


def test_eviction_close_failure_is_fatal(tmp_path, monkeypatch):
    original = StreamingTraceWriter._open_file
    def broken(self, path, mode):
        return FaultyHandle(original(self,path,mode), 'close')
    monkeypatch.setattr(StreamingTraceWriter, '_open_file', broken)
    with pytest.raises(OSError, match='flush failed'):
        with TraceOutput(tmp_path, 'decode0', 1, 2, max_open_files=1) as output:
            output.writer.write(0,0,'first')
            output.writer.write(0,1,'second')
    assert not (tmp_path/'traces').exists()


def test_final_close_failure_closes_other_handles(tmp_path, monkeypatch):
    original = StreamingTraceWriter._open_file
    handles = []
    def broken(self, path, mode):
        handle = original(self, path, mode)
        handles.append(handle)
        return FaultyHandle(handle, 'close')
    monkeypatch.setattr(StreamingTraceWriter, '_open_file', broken)
    with pytest.raises(OSError, match='flush failed'):
        with TraceOutput(tmp_path, 'decode0', 1, 3) as output:
            for core in range(3):
                output.writer.write(0, core, 'instruction')
    assert len(handles) == 3 and all(handle.closed for handle in handles)
    assert not (tmp_path/'traces').exists()


def test_cleanup_errors_do_not_hide_mapping_error(tmp_path, monkeypatch):
    original = StreamingTraceWriter._open_file
    monkeypatch.setattr(StreamingTraceWriter, '_open_file',
                        lambda self, path, mode: FaultyHandle(original(self, path, mode), 'close'))
    def fail_cleanup(path):
        raise PermissionError('cleanup denied')
    monkeypatch.setattr(module.shutil, 'rmtree', fail_cleanup)
    with pytest.raises(ValueError, match='mapping failed') as error:
        with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
            output.writer.write(0, 0, 'instruction')
            raise ValueError('mapping failed')
    assert any('flush failed' in note for note in error.value.__notes__)
    assert any('cleanup denied' in note for note in error.value.__notes__)
    assert not (tmp_path/'traces').exists()


def test_publish_failure_restores_previous_tree(tmp_path, monkeypatch):
    (tmp_path/'traces').mkdir()
    (tmp_path/'traces/old.csv').write_text('old')
    replace = module.os.replace
    def fail_staging(src, dst):
        if Path(src).name.startswith('.traces-stage2-'):
            raise OSError('rename failed')
        return replace(src, dst)
    monkeypatch.setattr(module.os, 'replace', fail_staging)
    with pytest.raises(OSError, match='rename failed'):
        with TraceOutput(tmp_path, 'decode0', 1, 1) as output:
            output.writer.finish_node(0,1)
    assert (tmp_path/'traces/old.csv').read_text() == 'old'
    assert not list(tmp_path.glob('.traces-*'))


def test_buffer_memory_does_not_grow_with_instruction_history(tmp_path):
    tracemalloc.start()
    try:
        with TraceOutput(tmp_path, 'decode0', 1, 12,
                         max_open_files=4, buffer_bytes=4096) as output:
            writer = output.writer
            for i in range(1000):
                writer.write(0,i%12,'instruction ' + str(i))
            early = tracemalloc.get_traced_memory()[0]
            for i in range(1000,100000):
                writer.write(0,i%12,'instruction ' + str(i))
            late = tracemalloc.get_traced_memory()[0]
            assert late-early < 128*1024
            assert writer.peak_open_files == 4
            writer.finish_node(0,12)
    finally:
        tracemalloc.stop()


def test_killed_process_leaves_only_private_staging(tmp_path):
    code = '''
import sys
from src.core_level.common.trace_writer import TraceOutput
with TraceOutput(sys.argv[1], 'decode0', 1, 1) as output:
    output.writer.write(0,0,'partial')
    print('ready',flush=True)
    sys.stdin.readline()
'''
    process = subprocess.Popen([sys.executable,'-c',code,str(tmp_path)],
                               stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
    try:
        import select
        readable,_,_ = select.select([process.stdout],[],[],10)
        assert readable and process.stdout.readline().strip() == 'ready'
        process.terminate()
        process.wait(timeout=10)
        assert process.returncode != 0
        assert not (tmp_path/'traces').exists()
        assert list(tmp_path.glob('.traces-stage2-*'))
    finally:
        if process.poll() is None:
            process.kill()
            process.wait(timeout=10)


def test_generator_failure_invalidates_stale_manifest(tmp_path, monkeypatch):
    from src import generate_traces as generator
    from types import SimpleNamespace
    (tmp_path/'logs').mkdir()
    system = tmp_path/'system.json'
    system.write_text(json.dumps({'decode': {'node_grid':[1,1], 'core_grid':[1,1]}}))
    manifest = tmp_path/'.wrapper_generation_manifest.json'
    manifest.write_text('old certificate')
    manifest.with_name(manifest.name+'.tmp').write_text('old temporary certificate')
    def fail(*args):
        raise ValueError('mapping failed')
    monkeypatch.chdir(tmp_path)
    monkeypatch.setattr(generator,'_generate_traces',fail)
    with pytest.raises(ValueError,match='mapping failed'):
        generator.generate_traces(SimpleNamespace(log='info', iter='decode0',
            system_config=str(system),outdir=str(tmp_path),layers='all',dtype='fp16'))
    assert not manifest.exists()
    assert not manifest.with_name(manifest.name+'.tmp').exists()
    assert not (tmp_path/'traces').exists()
