#pragma once

#include <cstddef>
#include <cstdint>

#include "common/ByteUtils.h"
#include "crypto/Sha256.h"

namespace veo {

// pseudoslucajni generator zasnovan na SHA 256
class RandomGenerator {
public:
    RandomGenerator(const ByteArray& key, uint8_t streamId);

    uint8_t nextByte();
    uint32_t nextUint32();

    // ravnomeran broj manji od granice
    uint32_t nextBelow(uint32_t limit);

private:
    void refill();

    ByteArray key;
    uint8_t streamId;
    uint64_t counter;
    Digest block;
    size_t blockPosition;
};

}
