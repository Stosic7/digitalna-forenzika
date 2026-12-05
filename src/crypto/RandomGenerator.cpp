#include "crypto/RandomGenerator.h"

#include "common/Error.h"

namespace veo {

RandomGenerator::RandomGenerator(const ByteArray& key, uint8_t streamId) : key(key), streamId(streamId) {
    counter = 0;
    blockPosition = block.size();
}

void RandomGenerator::refill() {
    // blok je hes kljuca i brojaca
    Sha256 hasher;
    hasher.update(key.data(), key.size());
    hasher.update(&streamId, 1);
    uint8_t counterBytes[8];
    for (int i = 0; i < 8; i++) {
        counterBytes[i] = static_cast<uint8_t>(counter >> (8 * i));
    }
    hasher.update(counterBytes, 8);
    block = hasher.finish();
    counter++;
    blockPosition = 0;
}

uint8_t RandomGenerator::nextByte() {
    if (blockPosition == block.size()) {
        refill();
    }
    return block[blockPosition++];
}

uint32_t RandomGenerator::nextUint32() {
    uint32_t value = 0;
    for (int i = 0; i < 4; i++) {
        value = (value << 8) | nextByte();
    }
    return value;
}

uint32_t RandomGenerator::nextBelow(uint32_t limit) {
    if (limit == 0) {
        throw StegoError("granica generatora mora biti pozitivna");
    }
    // odbacuju se vrednosti koje kvare ravnomernost
    uint32_t threshold = (0u - limit) % limit;
    uint32_t value = nextUint32();
    while (value < threshold) {
        value = nextUint32();
    }
    return value % limit;
}

}
