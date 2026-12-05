#include "analysis/Metrics.h"

#include <cmath>
#include <cstdlib>

#include "common/Error.h"

namespace veo {

namespace {

const double kMaxSampleValue = 255.0;

double psnrFromMse(double meanSquaredError) {
    return 10.0 * std::log10(kMaxSampleValue * kMaxSampleValue / meanSquaredError);
}

}

ImageDifference compareImages(const RasterImage& original, const RasterImage& modified) {
    if (original.width != modified.width || original.height != modified.height || original.channels != modified.channels) {
        throw StegoError("slike nemaju iste dimenzije pa se ne mogu porediti");
    }

    ImageDifference difference;
    double squaredSum = 0.0;
    for (size_t index = 0; index < original.samples.size(); index++) {
        int delta = static_cast<int>(modified.samples[index]) - static_cast<int>(original.samples[index]);
        if (delta == 0) {
            continue;
        }
        if (difference.changedSamples == 0) {
            difference.firstChangedIndex = index;
        }
        difference.lastChangedIndex = index;
        difference.changedSamples++;
        if ((original.samples[index] ^ modified.samples[index]) & 1) {
            difference.changedLowestBits++;
        }
        if (std::abs(delta) > difference.largestChange) {
            difference.largestChange = std::abs(delta);
        }
        squaredSum += static_cast<double>(delta) * delta;
    }

    difference.identical = difference.changedSamples == 0;
    if (!difference.identical) {
        difference.meanSquaredError = squaredSum / original.samples.size();
        difference.peakSignalToNoise = psnrFromMse(difference.meanSquaredError);
    }
    return difference;
}

double expectedPsnr(int bitsPerSample) {
    // razlika dve ravnomerne slucajne vrednosti
    double meanSquaredError = (std::pow(4.0, bitsPerSample) - 1.0) / 6.0;
    return psnrFromMse(meanSquaredError);
}

}
