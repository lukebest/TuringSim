"""Timing-row reader for the small, deterministic protocol test fixtures."""


def parse_timing(path):
    rows = {}  # uid -> (type, src, dst, fire, end)
    with open(path) as f:
        next(f)  # header
        for line in f:
            t = line.split()
            rows[t[0]] = (t[1], int(t[2]), int(t[3]), int(t[4]), int(t[5]))
    return rows
