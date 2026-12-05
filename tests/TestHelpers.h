#pragma once

#include <cstdint>
#include <string>

#include "common/ByteUtils.h"
#include "common/RasterImage.h"
#include "stego/Embedder.h"

namespace test {

// rucno slozen BMP fajl za testove
veo::ByteArray makeBmpFile(int width, int height, bool topDown);

veo::ByteArray randomBytes(size_t count, const std::string& seed);

// slika sa potpuno slucajnim uzorcima
veo::RasterImage makeNoiseImage(int width, int height, const std::string& seed);

// glatka slika sa blagim sumom
veo::RasterImage makeSmoothImage(int width, int height);

// slika u kojoj preovladjuju parne vrednosti
veo::RasterImage makeUnbalancedImage(int width, int height);

// slika ciji histogram strmo opada
veo::RasterImage makeSlopedImage(int width, int height);

// podesavanja sa malo iteracija zbog brzine
veo::StegoOptions fastOptions(const std::string& password, int bitsPerSample, veo::EmbedMethod method);

veo::ByteArray textBytes(const std::string& text);

}
