#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "common/ByteUtils.h"
#include "crypto/RandomGenerator.h"

namespace veo {

// redosled uzoraka u koje se upisuje
class PositionSequence {
public:
    PositionSequence(size_t sampleCount, const ByteArray& key, bool shuffled);

    // vraca indeks sledeceg uzorka
    size_t next();

private:
    size_t sampleCount;
    size_t issuedCount;
    bool shuffled;
    std::vector<uint32_t> order;
    RandomGenerator generator;
};

}
