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

const std::set<std::string> kKeys = {"id", "M",   "N",   "K",     "tm",     "tn",  "tk",       "a",
                                     "b",  "c",   "lda", "ldb",   "ldc",    "dtype", "cdtype", "out",
                                     "vec", "block_dim"};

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
        if (tok != "task") throw std::runtime_error(ctx + ": expected 'task', got '" + tok + "'");
        std::map<std::string, std::string> kv;
        while (in >> tok) {
            auto eq = tok.find('=');
            if (eq == std::string::npos || eq == 0 || eq + 1 == tok.size())
                throw std::runtime_error(ctx + ": expected key=value, got '" + tok + "'");
            std::string k = tok.substr(0, eq);
            if (!kKeys.count(k)) throw std::runtime_error(ctx + ": unknown key '" + k + "'");
            if (kv.count(k)) throw std::runtime_error(ctx + ": duplicate key '" + k + "'");
            kv[k] = tok.substr(eq + 1);
        }
        for (const char *req : {"M", "N", "K", "a", "b", "c"})
            if (!kv.count(req)) throw std::runtime_error(ctx + ": missing key '" + req + "'");
        auto u = [&](const std::string &k, std::uint64_t def) {
            return kv.count(k) ? parseUint(kv[k], ctx + ": " + k) : def;
        };
        TaskDesc d;
        d.id = static_cast<std::uint32_t>(u("id", t.tasks.size()));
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
        const std::uint64_t vec = u("vec", 0);
        if (vec > 1) throw std::runtime_error(ctx + ": vec must be 0 or 1");
        d.vecEpilogue = vec == 1;
        d.blockDim = static_cast<std::uint32_t>(u("block_dim", 1));
        if (!d.M || !d.N || !d.K) throw std::runtime_error(ctx + ": M, N and K must be positive");
        if (!d.tm || !d.tn || !d.tk) throw std::runtime_error(ctx + ": tm, tn and tk must be positive");
        if (!d.blockDim) throw std::runtime_error(ctx + ": block_dim must be positive");
        if (d.lda < d.K || d.ldb < d.N || d.ldc < d.N)
            throw std::runtime_error(ctx + ": leading dimensions must be >= the row length (lda>=K, ldb>=N, ldc>=N)");
        if (!ids.insert(d.id).second) throw std::runtime_error(ctx + ": duplicate task id " + std::to_string(d.id));
        t.tasks.push_back(d);
    }
    if (t.tasks.empty()) throw std::runtime_error(who + ": no tasks");
    return t;
}

std::uint64_t TaskTable::totalBlocks() const {
    std::uint64_t n = 0;
    for (const auto &d : tasks) n += d.blockDim;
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

} // namespace coresim
