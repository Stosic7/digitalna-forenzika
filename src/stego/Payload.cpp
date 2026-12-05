#include "stego/Payload.h"

#include "common/Error.h"
#include "crypto/Crc32.h"

namespace veo {

std::string cleanFileName(const std::string& fileName) {
    std::string name = baseName(fileName);
    // sumnjiva imena se menjaju bezbednim
    if (name.empty() || name == "." || name == "..") {
        return "izdvojeno.bin";
    }
    for (char& letter : name) {
        if (static_cast<unsigned char>(letter) < 32) {
            letter = '_';
        }
    }
    if (name.size() > kMaxFileNameLength) {
        name = name.substr(name.size() - kMaxFileNameLength);
    }
    return name;
}

ByteArray buildPayload(const std::string& fileName, const ByteArray& data) {
    std::string name = cleanFileName(fileName);
    if (data.size() > 0xFFFFFFFFull) {
        throw StegoError("datoteka je prevelika za zapis");
    }

    ByteArray payload(kPayloadHeaderSize, 0);
    for (int i = 0; i < 4; i++) {
        payload[i] = kPayloadMagic[i];
    }
    payload[4] = kPayloadVersion;
    payload[5] = static_cast<uint8_t>(name.size());
    writeLe32(payload, 6, static_cast<uint32_t>(data.size()));

    payload.insert(payload.end(), name.begin(), name.end());
    payload.insert(payload.end(), data.begin(), data.end());

    // suma pokriva ime i podatke
    uint32_t checksum = computeCrc32(payload.data() + kPayloadHeaderSize, payload.size() - kPayloadHeaderSize);
    writeLe32(payload, 10, checksum);
    return payload;
}

bool parsePayloadHeader(const ByteArray& headerBytes, PayloadHeader& header) {
    if (headerBytes.size() < kPayloadHeaderSize) {
        return false;
    }
    for (int i = 0; i < 4; i++) {
        if (headerBytes[i] != kPayloadMagic[i]) {
            return false;
        }
    }
    if (headerBytes[4] != kPayloadVersion) {
        return false;
    }
    header.nameLength = headerBytes[5];
    header.dataLength = readLe32(headerBytes, 6);
    header.checksum = readLe32(headerBytes, 10);
    return true;
}

}
