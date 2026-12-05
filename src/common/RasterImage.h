#pragma once

#include <cstddef>

#include "common/ByteUtils.h"

namespace veo {

// slika u memoriji nezavisna od formata
struct RasterImage {
    int width = 0;
    int height = 0;
    int channels = 3;
    ByteArray samples;

    size_t sampleCount() const {
        return samples.size();
    }
};

}
