#pragma once

#include "common/RasterImage.h"

namespace veo {

const int kAllChannels = -1;

// izdvaja jednu bitsku ravan slike
RasterImage extractBitPlane(const RasterImage& image, int bitIndex, int channel);

}
