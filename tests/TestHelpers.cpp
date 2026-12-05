#include "TestHelpers.h"

#include <cmath>

#include "crypto/RandomGenerator.h"

namespace test {

namespace {

const uint8_t kPaddingMarker = 0xAB;
const uint32_t kTestIterations = 50;

veo::RandomGenerator makeGenerator(const std::string& seed) {
    veo::ByteArray key(seed.begin(), seed.end());
    return veo::RandomGenerator(key, 9);
}

}

veo::ByteArray makeBmpFile(int width, int height, bool topDown) {
    size_t rowBytes = static_cast<size_t>(width) * 3;
    size_t stride = (rowBytes + 3) & ~static_cast<size_t>(3);
    size_t pixelDataSize = stride * height;
    veo::ByteArray file(54 + pixelDataSize, 0);

    file[0] = 'B';
    file[1] = 'M';
    veo::writeLe32(file, 2, static_cast<uint32_t>(file.size()));
    veo::writeLe32(file, 10, 54);
    veo::writeLe32(file, 14, 40);
    veo::writeLe32(file, 18, static_cast<uint32_t>(width));
    veo::writeLe32(file, 22, static_cast<uint32_t>(topDown ? -height : height));
    veo::writeLe16(file, 26, 1);
    veo::writeLe16(file, 28, 24);
    veo::writeLe32(file, 30, 0);
    veo::writeLe32(file, 34, static_cast<uint32_t>(pixelDataSize));

    veo::RandomGenerator generator = makeGenerator("bmp fajl");
    for (int row = 0; row < height; row++) {
        for (size_t i = 0; i < stride; i++) {
            // poravnanje namerno nije nula
            file[54 + row * stride + i] = i < rowBytes ? generator.nextByte() : kPaddingMarker;
        }
    }
    return file;
}

veo::ByteArray randomBytes(size_t count, const std::string& seed) {
    veo::RandomGenerator generator = makeGenerator(seed);
    veo::ByteArray bytes(count);
    for (uint8_t& value : bytes) {
        value = generator.nextByte();
    }
    return bytes;
}

veo::RasterImage makeNoiseImage(int width, int height, const std::string& seed) {
    veo::RasterImage image;
    image.width = width;
    image.height = height;
    image.channels = 3;
    image.samples = randomBytes(static_cast<size_t>(width) * height * 3, seed);
    return image;
}

veo::RasterImage makeSmoothImage(int width, int height) {
    veo::RasterImage image;
    image.width = width;
    image.height = height;
    image.channels = 3;
    image.samples.resize(static_cast<size_t>(width) * height * 3);
    veo::RandomGenerator generator = makeGenerator("glatka slika");
    for (int row = 0; row < height; row++) {
        for (int column = 0; column < width; column++) {
            for (int channel = 0; channel < 3; channel++) {
                double wave = std::sin(column / 23.0 + channel) * std::cos(row / 17.0) * 70.0;
                double slope = (column + row) * 40.0 / (width + height);
                // sum je zbir cetiri mala broja
                int noise = 0;
                for (int i = 0; i < 4; i++) {
                    noise += generator.nextByte() % 3;
                }
                int value = static_cast<int>(110.0 + wave + slope) + noise - 4;
                if (value < 0) {
                    value = 0;
                }
                if (value > 255) {
                    value = 255;
                }
                image.samples[(static_cast<size_t>(row) * width + column) * 3 + channel] = static_cast<uint8_t>(value);
            }
        }
    }
    return image;
}

veo::RasterImage makeUnbalancedImage(int width, int height) {
    veo::RasterImage image = makeNoiseImage(width, height, "neuravnotezena slika");
    veo::RandomGenerator generator = makeGenerator("izbor parnosti");
    for (uint8_t& sample : image.samples) {
        // oko tri cetvrtine uzoraka je parno
        bool makeEven = generator.nextByte() % 4 != 0;
        sample = static_cast<uint8_t>(makeEven ? sample & 0xFE : sample | 1);
    }
    return image;
}

veo::RasterImage makeSlopedImage(int width, int height) {
    veo::RasterImage image = makeNoiseImage(width, height, "nagib");
    veo::RandomGenerator generator = makeGenerator("geometrijska raspodela");
    for (uint8_t& sample : image.samples) {
        // svaka sledeca vrednost je redja
        uint8_t value = 0;
        while (value < 255 && generator.nextByte() >= 51) {
            value++;
        }
        sample = value;
    }
    return image;
}

veo::StegoOptions fastOptions(const std::string& password, int bitsPerSample, veo::EmbedMethod method) {
    veo::StegoOptions options;
    options.password = password;
    options.bitsPerSample = bitsPerSample;
    options.method = method;
    options.kdfIterations = kTestIterations;
    return options;
}

veo::ByteArray textBytes(const std::string& text) {
    return veo::ByteArray(text.begin(), text.end());
}

}
