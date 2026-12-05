#include "crypto/KeyDerivation.h"

#include "common/Error.h"

namespace veo {

HmacSha256::HmacSha256(const ByteArray& key) {
    uint8_t blockKey[64] = {0};
    // predugacak kljuc se prvo hesira
    if (key.size() > 64) {
        Digest shortKey = sha256(key);
        for (size_t i = 0; i < shortKey.size(); i++) {
            blockKey[i] = shortKey[i];
        }
    } else {
        for (size_t i = 0; i < key.size(); i++) {
            blockKey[i] = key[i];
        }
    }

    uint8_t innerPad[64];
    uint8_t outerPad[64];
    for (int i = 0; i < 64; i++) {
        innerPad[i] = blockKey[i] ^ 0x36;
        outerPad[i] = blockKey[i] ^ 0x5c;
    }
    innerStart.update(innerPad, 64);
    outerStart.update(outerPad, 64);
}

Digest HmacSha256::compute(const uint8_t* message, size_t length) const {
    // krece se od sacuvanog medjustanja
    Sha256 inner = innerStart;
    inner.update(message, length);
    Digest innerDigest = inner.finish();

    Sha256 outer = outerStart;
    outer.update(innerDigest.data(), innerDigest.size());
    return outer.finish();
}

Digest hmacSha256(const ByteArray& key, const ByteArray& message) {
    HmacSha256 hmac(key);
    return hmac.compute(message.data(), message.size());
}

ByteArray pbkdf2HmacSha256(const std::string& password, const ByteArray& salt, uint32_t iterations, size_t keyLength) {
    if (iterations == 0) {
        throw StegoError("broj iteracija mora biti veci od nule");
    }
    ByteArray passwordBytes(password.begin(), password.end());
    HmacSha256 hmac(passwordBytes);

    ByteArray derivedKey;
    uint32_t blockIndex = 1;
    while (derivedKey.size() < keyLength) {
        // prvi krug koristi so i brojac
        ByteArray firstInput = salt;
        firstInput.push_back(static_cast<uint8_t>(blockIndex >> 24));
        firstInput.push_back(static_cast<uint8_t>(blockIndex >> 16));
        firstInput.push_back(static_cast<uint8_t>(blockIndex >> 8));
        firstInput.push_back(static_cast<uint8_t>(blockIndex));

        Digest current = hmac.compute(firstInput.data(), firstInput.size());
        Digest blockResult = current;
        for (uint32_t round = 1; round < iterations; round++) {
            current = hmac.compute(current.data(), current.size());
            for (size_t i = 0; i < blockResult.size(); i++) {
                blockResult[i] ^= current[i];
            }
        }

        for (size_t i = 0; i < blockResult.size() && derivedKey.size() < keyLength; i++) {
            derivedKey.push_back(blockResult[i]);
        }
        blockIndex++;
    }
    return derivedKey;
}

}
