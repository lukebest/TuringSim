"""Bounded trace output and transactional publication for Stage 2.

Only rendered text is streamed. Instruction numbering, ordering and tensor
lifetime remain the generator's responsibility. State scales with cores, not
instructions: at most max_open_files buffered handles and a few sets of IDs.
"""

from collections import OrderedDict
import io
import logging
import os
from pathlib import Path
import shutil
import tempfile


def _note_cleanup_failure(error, message):
    if hasattr(error, 'add_note'):
        error.add_note(message)
    else:
        logging.warning('%s', message)


class StreamingTraceWriter:
    def __init__(self, directory, iteration, *, max_open_files=64,
                 buffer_bytes=64 * 1024):
        if type(max_open_files) is not int or max_open_files < 1:
            raise ValueError("max_open_files must be a positive integer")
        if type(buffer_bytes) is not int or buffer_bytes < 1:
            raise ValueError("buffer_bytes must be a positive integer")
        if (not iteration or Path(iteration).name != iteration
                or iteration in {'.', '..'} or '\\' in iteration):
            raise ValueError("iteration must be a simple directory name")
        self.directory = Path(directory)
        self.iteration = iteration
        self.max_open_files = max_open_files
        self.buffer_bytes = buffer_bytes
        self._handles = OrderedDict()
        self._initialized = set()
        self._finalized = set()
        self._closed = False
        self._failed = False
        self.peak_open_files = 0
        self.emitted_count = 0

    def _path(self, key):
        node, core = key
        if any(type(value) is not int or value < 0 for value in key):
            raise ValueError("node and core IDs must be nonnegative integers")
        return self.directory / f"node_{node}" / self.iteration / f"core_{core}.csv"

    def _check_open(self):
        if self._closed or self._failed:
            raise RuntimeError("trace writer is closed or failed")

    def _open_file(self, path, mode):
        # Binary output gives deterministic UTF-8 bytes and LF endings.
        return io.BufferedWriter(io.FileIO(path, mode), buffer_size=self.buffer_bytes)

    def write(self, node, core, line):
        self._check_open()
        key = node, core
        if key in self._finalized:
            raise RuntimeError(f"core {key} has already been finalized")
        try:
            handle = self._handles.get(key)
            if handle is None:
                if len(self._handles) >= self.max_open_files:
                    _, previous = self._handles.popitem(last=False)
                    previous.close()  # Flush errors must fail generation.
                path = self._path(key)
                path.parent.mkdir(parents=True, exist_ok=True)
                handle = self._open_file(path, 'ab' if key in self._initialized else 'xb')
                self._initialized.add(key)
                self._handles[key] = handle
                self.peak_open_files = max(self.peak_open_files, len(self._handles))
            else:
                self._handles.move_to_end(key)
            data = (line + '\n').encode('utf-8')
            if handle.write(data) != len(data):
                raise OSError(f"short trace write for core {key}")
            self.emitted_count += 1
        except BaseException:
            self._failed = True
            raise

    def finish_node(self, node, num_cores):
        self._check_open()
        try:
            for core in range(num_cores):
                key = node, core
                if key in self._finalized:
                    raise RuntimeError(f"core {key} has already been finalized")
                handle = self._handles.pop(key, None)
                if handle is not None:
                    handle.close()
                elif key not in self._initialized:
                    if len(self._handles) >= self.max_open_files:
                        _, previous = self._handles.popitem(last=False)
                        previous.close()
                    path = self._path(key)
                    path.parent.mkdir(parents=True, exist_ok=True)
                    with self._open_file(path, 'xb'):
                        pass  # Empty and synchronization-only cores are real outputs.
                    self._initialized.add(key)
                self._finalized.add(key)
        except BaseException:
            self._failed = True
            raise

    def close(self):
        self._closed = True
        error = None
        while self._handles:
            _, handle = self._handles.popitem()
            try:
                handle.close()
            except BaseException as exc:
                self._failed = True
                if error is None:
                    error = exc
        if error is not None:
            raise error


class TraceOutput:
    """Stage a complete tree; keep previous output intact until publication.

    On handled failure, staging is removed and old output is retained. A hard
    kill may leave a hidden staging/backup directory, but never publishes that
    incomplete tree. Replacing an existing nonempty directory needs two renames;
    if interrupted between them, old output is recoverable from the backup.
    This is failure-safe publication, not a power-loss/fsync durability promise.
    """

    def __init__(self, outdir, iteration, num_nodes, num_cores, *, streaming=True,
                 max_open_files=64, buffer_bytes=64 * 1024):
        self.target = Path(outdir).resolve() / 'traces'
        if self.target.is_symlink() or (self.target.exists() and not self.target.is_dir()):
            raise ValueError("trace output must be a directory, not a symlink or file")
        self.target.parent.mkdir(parents=True, exist_ok=True)
        self.staging = Path(tempfile.mkdtemp(prefix='.traces-stage2-', dir=self.target.parent))
        self.num_nodes, self.num_cores = num_nodes, num_cores
        try:
            self.writer = (StreamingTraceWriter(self.staging / 'decode', iteration,
                           max_open_files=max_open_files, buffer_bytes=buffer_bytes)
                           if streaming else None)
        except BaseException:
            shutil.rmtree(self.staging)
            raise

    def __enter__(self):
        return self

    def _publish(self):
        backup_root = None
        if self.target.exists():
            backup_root = Path(tempfile.mkdtemp(prefix='.traces-previous-', dir=self.target.parent))
        try:
            if backup_root is not None:
                os.replace(self.target, backup_root / 'traces')
            os.replace(self.staging, self.target)
        except BaseException:
            if (backup_root is not None and (backup_root / 'traces').exists()
                    and not self.target.exists()):
                os.replace(backup_root / 'traces', self.target)
            if backup_root is not None and not (backup_root / 'traces').exists():
                backup_root.rmdir()
            raise
        if backup_root is not None:
            # Output is complete. Backup cleanup failure must not discard it.
            try:
                shutil.rmtree(backup_root)
            except OSError:
                logging.warning("Completed traces published; old traces remain at %s", backup_root)

    def __exit__(self, exc_type, exc, traceback):
        failure = exc
        try:
            if self.writer is not None:
                try:
                    self.writer.close()
                except BaseException as close_error:
                    if exc is None:
                        raise
                    _note_cleanup_failure(exc, f"Trace writer cleanup also failed: {close_error}")
                finalized = self.writer._finalized
                if exc is None and (self.writer._failed or
                        len(finalized) != self.num_nodes * self.num_cores or
                        any(not (0 <= node < self.num_nodes and 0 <= core < self.num_cores)
                            for node, core in finalized)):
                    raise RuntimeError("refusing to publish failed or unfinished traces")
            if exc is None:
                self._publish()
        except BaseException as output_error:
            failure = output_error
            raise
        finally:
            if self.staging.exists():
                try:
                    shutil.rmtree(self.staging)
                except OSError as cleanup_error:
                    if failure is None:
                        raise
                    _note_cleanup_failure(failure, f"Trace staging cleanup also failed: {cleanup_error}")
        return False
