#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "common/ByteUtils.h"

namespace veo {

using Digest = std::array<uint8_t, 32>;

// racuna SHA 256 deo po deo
class Sha256 {
public:
    Sha256();
    void update(const uint8_t* data, size_t length);
    Digest finish();

private:
    void processBlock(const uint8_t* block);

    uint32_t state[8];
    uint8_t buffer[64];
    size_t bufferLength;
    uint64_t totalLength;
};

Digest sha256(const uint8_t* data, size_t length);
Digest sha256(const ByteArray& data);

}
