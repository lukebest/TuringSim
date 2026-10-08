"""Regression for signed 64-bit timing and compact TraceProtocol records.

An end-to-end DAG cannot practically run past INT_MAX in a test, so this probe
checks the public cycle-bearing interfaces that join generators, protocols,
Simulator, and Metrics. It catches a future accidental narrowing at compile
time without changing or linking the simulator. A tiny executable also checks
the compact operation payload and its copy semantics beyond 32-bit cycles.
"""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
NOC = HERE.parents[3] / "noc-simulator"

SOURCE = r"""
#include "Generator.h"
#include "Metrics.h"
#include "CHIProtocol.h"
#include "ReqRepProtocol.h"
#include "RequestProtocol.h"
#include "RateWithFixedCyclesGenerator.h"
#include "Simulator.h"
#include "TraceProtocol.h"
#include <cstdint>
#include <cassert>
#include <limits>
#include <type_traits>
#include <vector>

static_assert(std::is_same_v<utils::Cycle, std::int64_t>);
static_assert(std::numeric_limits<utils::Cycle>::is_signed);
static_assert(std::numeric_limits<utils::Cycle>::max() > 2147483647LL);
static_assert(std::is_same_v<decltype(Simulator::currentCycle), utils::Cycle>);
static_assert(std::is_same_v<decltype(Simulator::generationCycle)::value_type,
                             utils::Cycle>);
static_assert(std::is_same_v<decltype(Simulator::injectionCycle)::value_type,
                             utils::Cycle>);
static_assert(std::is_same_v<decltype(Simulator::deliveryCycle)::value_type,
                             utils::Cycle>);
static_assert(std::is_same_v<decltype(PacketInfo::packetLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(PacketInfo::injectionDelay), utils::Cycle>);
static_assert(std::is_same_v<decltype(PacketInfo::networkLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::totalCycles), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::minNetworkLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::maxNetworkLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::minPacketLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::maxPacketLatency), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::minInjectionDelay), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::maxInjectionDelay), utils::Cycle>);
static_assert(std::is_same_v<decltype(Metrics::maxPacketLatencyPerSource)::value_type,
                             utils::Cycle>);
static_assert(std::is_same_v<decltype(Generator::generationLimit), utils::Cycle>);
static_assert(std::is_same_v<decltype(RateWithFixedCyclesGenerator::cycles),
                             utils::Cycle>);
static_assert(std::is_same_v<decltype(RequestProtocol::currentCycle), utils::Cycle>);
static_assert(std::is_same_v<decltype(ReqRepProtocol::currentCycle), utils::Cycle>);
static_assert(std::is_same_v<decltype(CHIProtocol::currentCycle), utils::Cycle>);
static_assert(std::is_same_v<decltype(TraceProtocol::Op::cycles), utils::Cycle>);
static_assert(std::is_same_v<decltype(TraceProtocol::Op::fireCycle), utils::Cycle>);
static_assert(std::is_same_v<decltype(TraceProtocol::Op::endCycle), utils::Cycle>);
static_assert(sizeof(TraceProtocol::OpType) == 1);
static_assert(sizeof(TraceProtocol::Op) <= 32);
static_assert(std::is_trivially_copyable_v<TraceProtocol::Op>);

int main() {
    TraceProtocol::Op compute;
    compute.type = TraceProtocol::OpType::COMPUTE;
    compute.cycles = 5000000000LL;
    compute.fireCycle = 6000000000LL;
    compute.endCycle = 11000000000LL;
    TraceProtocol::Op comm;
    comm.type = TraceProtocol::OpType::COMM;
    comm.comm = {17, 2015};
    TraceProtocol::Op barrier;
    // Force vector reallocation/copy of both active union alternatives.
    std::vector<TraceProtocol::Op> ops;
    ops.push_back(compute);
    ops.push_back(comm);
    ops.push_back(barrier);
    assert(ops[0].cycles == 5000000000LL);
    assert(ops[0].fireCycle == 6000000000LL);
    assert(ops[0].endCycle == 11000000000LL);
    assert(ops[1].comm.src == 17 && ops[1].comm.dst == 2015);
    assert(ops[2].type == TraceProtocol::OpType::BARRIER);
    for (const auto &op : ops) {
        assert(op.pendingCount == 0);
    }
    assert(ops[1].fireCycle == -1 && ops[1].endCycle == -1);
}
"""


def compiler_command():
    configured = os.environ.get("CXX")
    if configured:
        return shlex.split(configured)
    for name in ("c++", "g++", "clang++", "cl"):
        path = shutil.which(name)
        if path:
            return [path]
    return None


def main():
    compiler = compiler_command()
    if not compiler:
        print("SKIP: no C++ compiler found for the 64-bit cycle-width probe")
        return 0

    include_dirs = [
        NOC / "include",
        NOC / "include" / "graphs",
        NOC / "include" / "routingAlgorithms",
        NOC / "include" / "arbiters",
        NOC / "include" / "generators",
        NOC / "include" / "generators" / "coreToMc",
        NOC / "include" / "generators" / "allToAll",
        NOC / "include" / "protocols",
    ]
    with tempfile.TemporaryDirectory(prefix="cycle_widths_") as tmp:
        source = Path(tmp) / "cycle_widths.cpp"
        source.write_text(SOURCE, encoding="utf-8")
        is_msvc = Path(compiler[0]).name.lower() in ("cl", "cl.exe")
        executable = Path(tmp) / ("cycle_widths.exe" if is_msvc else "cycle_widths")
        if is_msvc:
            cmd = compiler + ["/nologo", "/std:c++17", f"/Fe:{executable}"]
            cmd += [f"/I{path}" for path in include_dirs]
        else:
            cmd = compiler + ["-std=c++17", "-o", str(executable)]
            cmd += [f"-I{path}" for path in include_dirs]
        cmd.append(str(source))
        result = subprocess.run(cmd, capture_output=True, text=True, cwd=tmp)
        if result.returncode:
            sys.stderr.write(result.stdout + result.stderr)
            return result.returncode
        result = subprocess.run([str(executable)], capture_output=True, text=True)
        if result.returncode:
            sys.stderr.write(result.stdout + result.stderr)
            return result.returncode

    print("64-bit cycle and compact operation payload probes passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
