#include "stego/PositionSequence.h"

#include <utility>

#include "common/Error.h"

namespace veo {

namespace {

const uint8_t kPositionStream = 1;

}

PositionSequence::PositionSequence(size_t sampleCount, const ByteArray& key, bool shuffled)
    : sampleCount(sampleCount), issuedCount(0), shuffled(shuffled), generator(key, kPositionStream) {
    if (sampleCount > 0xFFFFFFFFull) {
        throw StegoError("slika ima previse uzoraka");
    }
    if (shuffled) {
        order.resize(sampleCount);
        for (size_t i = 0; i < sampleCount; i++) {
            order[i] = static_cast<uint32_t>(i);
        }
    }
}

size_t PositionSequence::next() {
    if (issuedCount >= sampleCount) {
        throw StegoError("u slici nema vise slobodnih uzoraka");
    }
    if (!shuffled) {
        return issuedCount++;
    }
    // jedan korak Fisher Yates mesanja
    uint32_t remaining = static_cast<uint32_t>(sampleCount - issuedCount);
    uint32_t offset = generator.nextBelow(remaining);
    std::swap(order[issuedCount], order[issuedCount + offset]);
    return order[issuedCount++];
}

}
