#pragma once

#include <cstdint>
#include <string>

#include "common/ByteUtils.h"
#include "crypto/Sha256.h"

namespace veo {

// racuna HMAC sa pripremljenim kljucem
class HmacSha256 {
public:
    explicit HmacSha256(const ByteArray& key);
    Digest compute(const uint8_t* message, size_t length) const;

private:
    Sha256 innerStart;
    Sha256 outerStart;
};

Digest hmacSha256(const ByteArray& key, const ByteArray& message);

// izvodjenje kljuca iz lozinke
ByteArray pbkdf2HmacSha256(const std::string& password, const ByteArray& salt, uint32_t iterations, size_t keyLength);

}
