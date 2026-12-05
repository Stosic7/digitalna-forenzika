#pragma once

#include <cstddef>

#include "common/RasterImage.h"

namespace veo {

// mere razlike izmedju dve slike
struct ImageDifference {
    double meanSquaredError = 0.0;
    double peakSignalToNoise = 0.0;
    bool identical = true;
    size_t changedSamples = 0;
    size_t changedLowestBits = 0;
    int largestChange = 0;
    size_t firstChangedIndex = 0;
    size_t lastChangedIndex = 0;
};

ImageDifference compareImages(const RasterImage& original, const RasterImage& modified);

// ocekivani PSNR za punu LSB zamenu
double expectedPsnr(int bitsPerSample);

}
