#include "memsim/interleave/DawModes.h"

namespace memsim {
namespace intlv {

namespace {

int bit(std::uint64_t a, int i) { return static_cast<int>((a >> i) & 1); }
std::uint64_t lowMask(int bits) { return bits >= 64 ? ~std::uint64_t(0) : (std::uint64_t(1) << bits) - 1; }

// IO port and COC local pipe from the HA's partition (doc 3.4 step 9).
void coc(const InterleaveConfig &c, DawResult &d) {
    const int partition = d.haId % c.partitionNum;
    d.ioPortId = partition & 1;
    d.cobLocalPipeId = c.cobVhSeparate ? ((d.symIdDMC & 1) | (d.ioPortId << 1)) : (d.symIdBA & 3);
    d.cobLocalBankId = (d.symIdBA >> 2) & 1;
}

} // namespace

DawResult dawMode4(const InterleaveConfig &c, std::uint64_t pa) {
    const std::uint64_t a = pa >> c.intlvLog;
    const int lb = c.lowBits();
    const std::uint64_t low = a & lowMask(lb), high = lb >= 64 ? 0 : a >> lb;
    const std::uint64_t p = c.ipoly.permute(low) | (lb >= 64 ? 0 : high << lb);
    const std::uint64_t mod = c.modBits == 0 ? p : ((p & lowMask(lb)) >> c.modBits) | (high << (lb - c.modBits));
    DawResult d;
    d.asymId = static_cast<int>(mod % static_cast<std::uint64_t>(c.nWays));
    const int local = static_cast<int>(p & lowMask(c.localHaBits));
    d.symIdDMC = static_cast<int>((p >> c.localHaBits) & lowMask(c.dmcBits));
    d.symIdBA = static_cast<int>((p >> (c.localHaBits + c.dmcBits)) & lowMask(c.baBits));
    d.haId = d.asymId * (1 << c.localHaBits) + local;
    d.haPipId = d.symIdDMC;
    coc(c, d);
    return d;
}

DawResult dawMode1(const InterleaveConfig &c, std::uint64_t a) {
    // partitionId[4:0] = a[9+i] ^ a[14+i] ^ a[19+i]
    int partition = 0;
    for (int i = 0; i < 5; i++) partition |= (bit(a, 9 + i) ^ bit(a, 14 + i) ^ bit(a, 19 + i)) << i;
    // memDieBitNum = 0 (single memory die); MSD high bits = 0
    const std::uint64_t raw = ((a >> 17) & 0x3F) << 1 | ((a >> 14) & 1);
    const int multiWay = static_cast<int>(raw % 3);
    const std::uint64_t divThree = raw / 3;
    DawResult d;
    d.haPipId = bit(a, 15) ^ bit(a, 25) ^ bit(a, 30) ^ static_cast<int>(divThree & 1);
    d.symIdDMC = d.haPipId;
    const int perDie = c.hhaNum; // hhaCntPerDie
    d.haId = (multiWay + partition * perDie / (c.partitionNum << 1)) % c.hhaNum;
    d.asymId = multiWay;
    // TOP die: 3DIO a[14]^a[24]^a[29]; COC pipe {15,25,30},{16,26,31}; bank a[28]
    d.ioPortId = bit(a, 14) ^ bit(a, 24) ^ bit(a, 29);
    d.cobLocalPipeId = (bit(a, 15) ^ bit(a, 25) ^ bit(a, 30)) | (bit(a, 16) ^ bit(a, 26) ^ bit(a, 31)) << 1;
    d.cobLocalBankId = bit(a, 28);
    return d;
}

DawResult dawMode3(const InterleaveConfig &c, std::uint64_t pa) {
    std::uint64_t x = (pa >> c.intlvLog) ^ (c.seed * 0x9E3779B97F4A7C15ULL);
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    DawResult d;
    d.haId = static_cast<int>(x % static_cast<std::uint64_t>(c.hhaNum));
    const std::uint64_t r = x >> 32;
    d.haPipId = static_cast<int>(r & 1);
    d.symIdDMC = static_cast<int>((r >> 1) & 1);
    d.symIdBA = static_cast<int>(((r >> 2) & 1) << 2); // only the cobLocalBankId bit is drawn
    coc(c, d);
    return d;
}

} // namespace intlv
} // namespace memsim
