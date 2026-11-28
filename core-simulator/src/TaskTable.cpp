#include "coresim/api/TaskTable.h"
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace coresim {

namespace {

DType parseDType(const std::string &s, const std::string &ctx) {
    if (s == "int8") return DType::Int8;
    if (s == "fp16") return DType::Fp16;
    if (s == "bf16") return DType::Bf16;
    if (s == "fp32") return DType::Fp32;
    throw std::runtime_error(ctx + ": unknown dtype '" + s + "' (int8|fp16|bf16|fp32)");
}

OutMode parseOut(const std::string &s, const std::string &ctx) {
    if (s == "write") return OutMode::Write;
    if (s == "atomic_f32") return OutMode::AtomicF32;
    if (s == "atomic_load") return OutMode::AtomicLoad;
    throw std::runtime_error(ctx + ": unknown out mode '" + s + "' (write|atomic_f32|atomic_load)");
}

MbKernel parseMbKernel(const std::string &s, const std::string &ctx) {
    if (s == "nz") return MbKernel::Nz;
    if (s == "aic_access") return MbKernel::AicAccess;
    if (s == "nz_v2") return MbKernel::NzV2;
    if (s == "ndnz_v3") return MbKernel::NdNzV3;
    throw std::runtime_error(ctx + ": unknown microbench kernel '" + s + "' (nz|aic_access|nz_v2|ndnz_v3)");
}

bool parseBool01(const std::string &s, const std::string &key, const std::string &ctx) {
    const std::uint64_t v = parseUint(s, ctx + ": " + key);
    if (v > 1) throw std::runtime_error(ctx + ": " + key + " must be 0 or 1");
    return v == 1;
}

const std::set<std::string> kGemmKeys = {"id",    "M",      "N",     "K",     "tm",        "tn",     "tk",
                                         "a",     "b",      "c",     "lda",   "ldb",       "ldc",    "dtype",
                                         "cdtype", "out",   "vec",   "block_dim", "warmup", "barrier"};

const std::set<std::string> kMbKeys = {
    "id",      "kernel",          "a",          "c",         "req",          "stride",
    "rd_tile", "wr_tile",         "rd",         "wr",        "instr_offset", "loop",
    "block_dim", "block_offset",  "stride_backward", "stride_backward_unit", "src_d",
    "cut_type", "k_cut",          "compute_div", "block_per_group", "shift_block",
    "out",     "warmup",          "barrier",
};

std::map<std::string, std::string> parseKvLine(std::istringstream &in, const std::set<std::string> &allowed,
                                               const std::string &ctx) {
    std::map<std::string, std::string> kv;
    std::string tok;
    while (in >> tok) {
        auto eq = tok.find('=');
        if (eq == std::string::npos || eq == 0 || eq + 1 == tok.size())
            throw std::runtime_error(ctx + ": expected key=value, got '" + tok + "'");
        std::string k = tok.substr(0, eq);
        if (!allowed.count(k)) throw std::runtime_error(ctx + ": unknown key '" + k + "'");
        if (kv.count(k)) throw std::runtime_error(ctx + ": duplicate key '" + k + "'");
        kv[k] = tok.substr(eq + 1);
    }
    return kv;
}

} // namespace

TaskTable TaskTable::load(const std::string &path) {
    std::ifstream in(path);
    if (!in.is_open()) throw std::runtime_error("cannot open workload file: " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), path);
}

TaskTable TaskTable::parse(const std::string &text, const std::string &who) {
    TaskTable t;
    std::set<std::uint32_t> ids;
    bool seenMeasured = false;
    std::istringstream lines(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(lines, line)) {
        lineNo++;
        auto hash = line.find('#');
        if (hash != std::string::npos) line.resize(hash);
        std::istringstream in(line);
        std::string tok;
        if (!(in >> tok)) continue;
        const std::string ctx = who + ":" + std::to_string(lineNo);
        if (tok != "task" && tok != "microbench")
            throw std::runtime_error(ctx + ": expected 'task' or 'microbench', got '" + tok + "'");
        const bool isMb = tok == "microbench";
        auto kv = parseKvLine(in, isMb ? kMbKeys : kGemmKeys, ctx);
        auto u = [&](const std::string &k, std::uint64_t def) {
            return kv.count(k) ? parseUint(kv[k], ctx + ": " + k) : def;
        };
        auto flag = [&](const std::string &k, bool def) {
            return kv.count(k) ? parseBool01(kv[k], k, ctx) : def;
        };

        TaskDesc d;
        d.id = static_cast<std::uint32_t>(u("id", t.tasks.size()));
        d.warmup = flag("warmup", false);
        d.barrier = flag("barrier", d.warmup) || d.warmup;
        if (d.warmup && seenMeasured)
            throw std::runtime_error(ctx + ": warmup tasks must precede measured tasks");
        if (!d.warmup) seenMeasured = true;

        if (!isMb) {
            for (const char *req : {"M", "N", "K", "a", "b", "c"})
                if (!kv.count(req)) throw std::runtime_error(ctx + ": missing key '" + req + "'");
            d.kind = TaskKind::Gemm;
            d.M = u("M", 0);
            d.N = u("N", 0);
            d.K = u("K", 0);
            d.tm = u("tm", 128);
            d.tn = u("tn", 128);
            d.tk = u("tk", 64);
            d.a = u("a", 0);
            d.b = u("b", 0);
            d.c = u("c", 0);
            d.lda = u("lda", d.K);
            d.ldb = u("ldb", d.N);
            d.ldc = u("ldc", d.N);
            d.dtype = parseDType(kv.count("dtype") ? kv["dtype"] : "fp16", ctx);
            d.cdtype = kv.count("cdtype") ? parseDType(kv["cdtype"], ctx) : d.dtype;
            d.out = parseOut(kv.count("out") ? kv["out"] : "write", ctx);
            d.vecEpilogue = flag("vec", false);
            d.blockDim = static_cast<std::uint32_t>(u("block_dim", 1));
            if (!d.M || !d.N || !d.K) throw std::runtime_error(ctx + ": M, N and K must be positive");
            if (!d.tm || !d.tn || !d.tk) throw std::runtime_error(ctx + ": tm, tn and tk must be positive");
            if (!d.blockDim) throw std::runtime_error(ctx + ": block_dim must be positive");
            if (d.lda < d.K || d.ldb < d.N || d.ldc < d.N)
                throw std::runtime_error(ctx + ": leading dimensions must be >= the row length (lda>=K, ldb>=N, ldc>=N)");
        } else {
            for (const char *req : {"kernel", "req"})
                if (!kv.count(req)) throw std::runtime_error(ctx + ": missing key '" + req + "'");
            d.kind = TaskKind::MicroBench;
            d.mbKernel = parseMbKernel(kv["kernel"], ctx);
            d.reqSize = static_cast<std::uint32_t>(u("req", 0));
            d.rdPerBlock = u("rd", 0);
            d.wrPerBlock = u("wr", 0);
            d.rdTileSize = u("rd_tile", 0);
            d.wrTileSize = u("wr_tile", 0);
            d.repeats = static_cast<std::uint32_t>(u("loop", 1));
            d.blockDim = static_cast<std::uint32_t>(u("block_dim", 120));
            d.out = parseOut(kv.count("out") ? kv["out"] : "write", ctx);
            d.a = u("a", 0);
            d.c = kv.count("c") ? u("c", 0) : d.a;
            const bool defBlockOff = d.mbKernel == MbKernel::Nz;
            d.blockOffsetEn = flag("block_offset", defBlockOff);
            d.reqStride = u("stride", d.reqSize);
            d.instrOffset = u("instr_offset", 0);
            d.strideBackwardEn = flag("stride_backward", false);
            d.strideBackwardUnit = u("stride_backward_unit", 0);
            d.srcD = u("src_d", 0);
            d.cutType = static_cast<std::uint32_t>(u("cut_type", 1));
            d.kCutSize = static_cast<std::uint32_t>(u("k_cut", 1));
            d.computeDivision = static_cast<std::uint32_t>(u("compute_div", 8));
            d.blockPerGroup = static_cast<std::uint32_t>(u("block_per_group", 1));
            d.shiftBlock = static_cast<std::uint32_t>(u("shift_block", 0));

            if (!d.reqSize) throw std::runtime_error(ctx + ": req must be positive");
            if (!d.blockDim) throw std::runtime_error(ctx + ": block_dim must be positive");
            if (!d.blockPerGroup) throw std::runtime_error(ctx + ": block_per_group must be positive");
            if (!d.repeats) throw std::runtime_error(ctx + ": loop must be positive");
            if (!d.rdPerBlock && !d.wrPerBlock)
                throw std::runtime_error(ctx + ": at least one of rd or wr must be positive");
            if (d.rdPerBlock > 0) {
                if (!kv.count("a")) throw std::runtime_error(ctx + ": missing key 'a' for read task");
                if (!d.rdTileSize || d.rdPerBlock % d.rdTileSize != 0 || d.rdTileSize % d.reqSize != 0)
                    throw std::runtime_error(ctx + ": rd must be a multiple of rd_tile and rd_tile a multiple of req");
            }
            if (d.wrPerBlock > 0) {
                if (!kv.count("c") && !kv.count("a"))
                    throw std::runtime_error(ctx + ": missing key 'c' (or 'a') for write task");
                if (!d.wrTileSize || d.wrPerBlock % d.wrTileSize != 0 || d.wrTileSize % d.reqSize != 0)
                    throw std::runtime_error(ctx + ": wr must be a multiple of wr_tile and wr_tile a multiple of req");
            }
            if (d.mbKernel == MbKernel::Nz) {
                if (!d.reqStride) throw std::runtime_error(ctx + ": nz requires positive stride");
                if (d.rdPerBlock > 0 && d.wrPerBlock > 0 &&
                    (d.rdPerBlock / d.rdTileSize) != (d.wrPerBlock / d.wrTileSize))
                    throw std::runtime_error(ctx + ": nz requires rd/rd_tile == wr/wr_tile");
            } else if (d.mbKernel == MbKernel::AicAccess) {
                if (d.rdPerBlock > 0 && d.wrPerBlock > 0)
                    throw std::runtime_error(ctx + ": aic_access must be read-only (wr=0) or write-only (rd=0)");
                if (!d.reqStride) throw std::runtime_error(ctx + ": aic_access requires positive stride");
            } else {
                // NzV2 and NdNzV3
                if (d.wrPerBlock > 0)
                    throw std::runtime_error(ctx + ": nz_v2/ndnz_v3 currently support read-only (wr=0)");
                if (!d.srcD || d.srcD < d.reqSize)
                    throw std::runtime_error(ctx + ": nz_v2/ndnz_v3 requires src_d >= req");
                if (d.cutType > 1) throw std::runtime_error(ctx + ": cut_type must be 0 or 1");
                if (d.cutType == 1 && d.srcD % d.reqSize != 0)
                    throw std::runtime_error(ctx + ": cut_type=1 requires src_d to be a multiple of req");
            }
        }
        if (!ids.insert(d.id).second) throw std::runtime_error(ctx + ": duplicate task id " + std::to_string(d.id));
        t.tasks.push_back(d);
    }
    if (t.tasks.empty()) throw std::runtime_error(who + ": no tasks");
    return t;
}

bool TaskTable::hasWarmup() const {
    for (const auto &d : tasks)
        if (d.warmup) return true;
    return false;
}

std::uint64_t TaskTable::totalBlocks() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks) n += d.blockDim;
    return n;
}

std::uint64_t TaskTable::measuredBlocks() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks)
        if (!d.warmup) n += d.blockDim;
    return n;
}

std::uint64_t TaskTable::readBytes() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks) n += d.readBytes();
    return n;
}

std::uint64_t TaskTable::writeBytes() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks) n += d.writeBytes();
    return n;
}

std::uint64_t TaskTable::measuredReadBytes() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks)
        if (!d.warmup) n += d.readBytes();
    return n;
}

std::uint64_t TaskTable::measuredWriteBytes() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks)
        if (!d.warmup) n += d.writeBytes();
    return n;
}

} // namespace coresim
