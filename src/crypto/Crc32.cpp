#include "crypto/Crc32.h"

#include <array>

namespace veo {

namespace {

const uint32_t kPolynomial = 0xEDB88320u;

// tabela se racuna jednom pri pokretanju
std::array<uint32_t, 256> buildTable() {
    std::array<uint32_t, 256> table{};
    for (uint32_t index = 0; index < 256; index++) {
        uint32_t value = index;
        for (int bit = 0; bit < 8; bit++) {
            if (value & 1) {
                value = (value >> 1) ^ kPolynomial;
            } else {
                value = value >> 1;
            }
        }
        table[index] = value;
    }
    return table;
}

}

uint32_t computeCrc32(const uint8_t* data, size_t length) {
    static const std::array<uint32_t, 256> table = buildTable();
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < length; i++) {
        crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

uint32_t computeCrc32(const ByteArray& data) {
    return computeCrc32(data.data(), data.size());
}

}
