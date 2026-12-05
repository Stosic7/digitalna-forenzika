#pragma once

#include <vector>

#include "common/RasterImage.h"

namespace veo {

// udeli regularnih i singularnih grupa
struct RsGroupCounts {
    double regularPositive = 0.0;
    double singularPositive = 0.0;
    double regularNegative = 0.0;
    double singularNegative = 0.0;
};

struct RsChannelResult {
    RsGroupCounts original;
    RsGroupCounts flipped;
    double estimatedFill = 0.0;
};

struct RsResult {
    std::vector<RsChannelResult> channels;
    double averageFill = 0.0;
};

RsResult rsAnalysis(const RasterImage& image);

}
