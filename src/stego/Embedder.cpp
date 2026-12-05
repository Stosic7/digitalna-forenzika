#include "stego/Embedder.h"

#include "common/Error.h"
#include "crypto/Crc32.h"
#include "crypto/KeyDerivation.h"
#include "crypto/RandomGenerator.h"
#include "crypto/Sha256.h"
#include "stego/Payload.h"
#include "stego/PositionSequence.h"

namespace veo {

namespace {

const uint8_t kMaskStream = 2;
const uint8_t kDirectionStream = 3;
const size_t kKeyLength = 32;

struct StegoKey {
    ByteArray key;
    bool hasPassword = false;
};

void appendLe32(ByteArray& bytes, uint32_t value) {
    for (int i = 0; i < 4; i++) {
        bytes.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
    }
}

// kljuc zavisi od lozinke i dimenzija
StegoKey makeKey(const RasterImage& image, const StegoOptions& options) {
    StegoKey stegoKey;
    stegoKey.hasPassword = !options.password.empty();
    if (!stegoKey.hasPassword) {
        // bez lozinke kljuc je javna konstanta
        const std::string label = "veo bez lozinke";
        Digest digest = sha256(reinterpret_cast<const uint8_t*>(label.data()), label.size());
        stegoKey.key.assign(digest.begin(), digest.end());
        return stegoKey;
    }
    ByteArray salt = {'v', 'e', 'o'};
    appendLe32(salt, static_cast<uint32_t>(image.width));
    appendLe32(salt, static_cast<uint32_t>(image.height));
    stegoKey.key = pbkdf2HmacSha256(options.password, salt, options.kdfIterations, kKeyLength);
    return stegoKey;
}

void checkBitsPerSample(int bitsPerSample) {
    if (bitsPerSample < 1 || bitsPerSample > kMaxBitsPerSample) {
        throw StegoError("broj bitova po uzorku mora biti od 1 do 4");
    }
}

// isti postupak maskira i skida masku
void applyMask(ByteArray& bytes, RandomGenerator& maskGenerator) {
    for (uint8_t& value : bytes) {
        value ^= maskGenerator.nextByte();
    }
}

int payloadBit(const ByteArray& payload, size_t bitIndex) {
    size_t byteIndex = bitIndex / 8;
    if (byteIndex >= payload.size()) {
        return 0;
    }
    return (payload[byteIndex] >> (7 - bitIndex % 8)) & 1;
}

// zamena najnizih bitova uzorka
uint8_t replaceBits(uint8_t sample, uint8_t chunk, int bitsPerSample) {
    uint8_t mask = static_cast<uint8_t>((1 << bitsPerSample) - 1);
    return static_cast<uint8_t>((sample & ~mask) | chunk);
}

// matching menja uzorak za jedan
uint8_t matchBit(uint8_t sample, uint8_t bit, RandomGenerator& directionGenerator) {
    if ((sample & 1) == bit) {
        return sample;
    }
    if (sample == 0) {
        return 1;
    }
    if (sample == 255) {
        return 254;
    }
    bool goUp = (directionGenerator.nextByte() & 1) == 1;
    return static_cast<uint8_t>(goUp ? sample + 1 : sample - 1);
}

// cita bitove iz uzoraka zadatim redom
class SampleBitReader {
public:
    SampleBitReader(const RasterImage& image, PositionSequence& positions, int bitsPerSample)
        : image(image), positions(positions), bitsPerSample(bitsPerSample) {
        chunk = 0;
        availableBits = 0;
    }

    ByteArray readBytes(size_t count) {
        ByteArray bytes(count, 0);
        for (size_t i = 0; i < count; i++) {
            uint8_t value = 0;
            for (int bit = 0; bit < 8; bit++) {
                value = static_cast<uint8_t>((value << 1) | readBit());
            }
            bytes[i] = value;
        }
        return bytes;
    }

private:
    int readBit() {
        if (availableBits == 0) {
            uint8_t mask = static_cast<uint8_t>((1 << bitsPerSample) - 1);
            chunk = image.samples[positions.next()] & mask;
            availableBits = bitsPerSample;
        }
        availableBits--;
        return (chunk >> availableBits) & 1;
    }

    const RasterImage& image;
    PositionSequence& positions;
    int bitsPerSample;
    uint8_t chunk;
    int availableBits;
};

// pokusaj izdvajanja sa zadatim brojem bitova
bool tryExtract(const RasterImage& image, const StegoKey& stegoKey, int bitsPerSample, ExtractedFile& result) {
    size_t capacityBytes = totalCapacityBytes(image, bitsPerSample);
    if (capacityBytes < kPayloadHeaderSize) {
        return false;
    }

    PositionSequence positions(image.sampleCount(), stegoKey.key, stegoKey.hasPassword);
    RandomGenerator maskGenerator(stegoKey.key, kMaskStream);
    SampleBitReader reader(image, positions, bitsPerSample);

    ByteArray headerBytes = reader.readBytes(kPayloadHeaderSize);
    if (stegoKey.hasPassword) {
        applyMask(headerBytes, maskGenerator);
    }
    PayloadHeader header;
    if (!parsePayloadHeader(headerBytes, header)) {
        return false;
    }

    // duzina mora da stane u sliku
    uint64_t totalLength = kPayloadHeaderSize + static_cast<uint64_t>(header.nameLength) + header.dataLength;
    if (totalLength > capacityBytes) {
        throw StegoError("zaglavlje skrivenog sadrzaja je osteceno, duzina prelazi kapacitet slike");
    }

    ByteArray body = reader.readBytes(static_cast<size_t>(header.nameLength) + header.dataLength);
    if (stegoKey.hasPassword) {
        applyMask(body, maskGenerator);
    }
    if (computeCrc32(body) != header.checksum) {
        throw StegoError("kontrolna suma se ne slaze, skriveni sadrzaj je ostecen");
    }

    std::string storedName(body.begin(), body.begin() + header.nameLength);
    result.fileName = cleanFileName(storedName);
    result.data.assign(body.begin() + header.nameLength, body.end());
    result.bitsPerSample = bitsPerSample;
    return true;
}

}

size_t totalCapacityBytes(const RasterImage& image, int bitsPerSample) {
    checkBitsPerSample(bitsPerSample);
    return image.sampleCount() * static_cast<size_t>(bitsPerSample) / 8;
}

size_t maxFileSize(const RasterImage& image, int bitsPerSample, size_t nameLength) {
    size_t capacityBytes = totalCapacityBytes(image, bitsPerSample);
    size_t overhead = kPayloadHeaderSize + nameLength;
    if (capacityBytes <= overhead) {
        return 0;
    }
    return capacityBytes - overhead;
}

EmbedReport embedFile(RasterImage& image, const std::string& fileName, const ByteArray& data, const StegoOptions& options) {
    checkBitsPerSample(options.bitsPerSample);
    if (options.method == EmbedMethod::Match && options.bitsPerSample != 1) {
        throw StegoError("LSB matching radi samo sa jednim bitom po uzorku");
    }

    ByteArray payload = buildPayload(fileName, data);
    size_t capacityBytes = totalCapacityBytes(image, options.bitsPerSample);
    if (payload.size() > capacityBytes) {
        throw StegoError("sadrzaj je veci od kapaciteta slike, potrebno bajtova " + std::to_string(payload.size()) +
            ", a staje " + std::to_string(capacityBytes));
    }

    StegoKey stegoKey = makeKey(image, options);
    if (stegoKey.hasPassword) {
        RandomGenerator maskGenerator(stegoKey.key, kMaskStream);
        applyMask(payload, maskGenerator);
    }

    PositionSequence positions(image.sampleCount(), stegoKey.key, stegoKey.hasPassword);
    RandomGenerator directionGenerator(stegoKey.key, kDirectionStream);

    size_t totalBits = payload.size() * 8;
    size_t usedSamples = (totalBits + options.bitsPerSample - 1) / options.bitsPerSample;
    size_t changedSamples = 0;
    size_t bitIndex = 0;

    for (size_t i = 0; i < usedSamples; i++) {
        // sledeca grupa bitova poruke
        uint8_t chunk = 0;
        for (int bit = 0; bit < options.bitsPerSample; bit++) {
            chunk = static_cast<uint8_t>((chunk << 1) | payloadBit(payload, bitIndex));
            bitIndex++;
        }

        size_t position = positions.next();
        uint8_t oldValue = image.samples[position];
        uint8_t newValue = oldValue;
        if (options.method == EmbedMethod::Replace) {
            newValue = replaceBits(oldValue, chunk, options.bitsPerSample);
        } else {
            newValue = matchBit(oldValue, chunk, directionGenerator);
        }
        if (newValue != oldValue) {
            changedSamples++;
        }
        image.samples[position] = newValue;
    }

    EmbedReport report;
    report.payloadBytes = payload.size();
    report.capacityBytes = capacityBytes;
    report.usedSamples = usedSamples;
    report.changedSamples = changedSamples;
    report.fillRatio = image.sampleCount() == 0 ? 0.0 : static_cast<double>(usedSamples) / image.sampleCount();
    return report;
}

ExtractedFile extractFile(const RasterImage& image, const StegoOptions& options) {
    int firstBits = 1;
    int lastBits = kMaxBitsPerSample;
    if (options.bitsPerSample != 0) {
        checkBitsPerSample(options.bitsPerSample);
        firstBits = options.bitsPerSample;
        lastBits = options.bitsPerSample;
    }

    StegoKey stegoKey = makeKey(image, options);
    for (int bitsPerSample = firstBits; bitsPerSample <= lastBits; bitsPerSample++) {
        ExtractedFile result;
        if (tryExtract(image, stegoKey, bitsPerSample, result)) {
            return result;
        }
    }
    throw StegoError("skriveni sadrzaj nije pronadjen, slika je cista ili lozinka nije tacna");
}

int findPlainSignature(const RasterImage& image) {
    StegoOptions options;
    StegoKey stegoKey = makeKey(image, options);
    for (int bitsPerSample = 1; bitsPerSample <= kMaxBitsPerSample; bitsPerSample++) {
        if (totalCapacityBytes(image, bitsPerSample) < kPayloadHeaderSize) {
            continue;
        }
        PositionSequence positions(image.sampleCount(), stegoKey.key, false);
        SampleBitReader reader(image, positions, bitsPerSample);
        ByteArray headerBytes = reader.readBytes(kPayloadHeaderSize);
        PayloadHeader header;
        if (parsePayloadHeader(headerBytes, header)) {
            return bitsPerSample;
        }
    }
    return 0;
}

}
