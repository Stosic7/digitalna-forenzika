#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "common/ByteUtils.h"

namespace veo {

const uint8_t kPayloadMagic[4] = {'V', 'E', 'O', 'S'};
const uint8_t kPayloadVersion = 1;
const size_t kPayloadHeaderSize = 14;
const size_t kMaxFileNameLength = 255;

// polja iz zaglavlja skrivenog sadrzaja
struct PayloadHeader {
    uint8_t nameLength = 0;
    uint32_t dataLength = 0;
    uint32_t checksum = 0;
};

// slaze zaglavlje ime i podatke
ByteArray buildPayload(const std::string& fileName, const ByteArray& data);

// vraca false ako potpis ne odgovara
bool parsePayloadHeader(const ByteArray& headerBytes, PayloadHeader& header);

// uklanja putanju iz imena fajla
std::string cleanFileName(const std::string& fileName);

}
