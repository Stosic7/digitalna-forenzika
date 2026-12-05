#pragma once

#include <cstddef>
#include <cstdint>

#include "common/ByteUtils.h"

namespace veo {

// kontrolna suma za proveru integriteta
uint32_t computeCrc32(const uint8_t* data, size_t length);
uint32_t computeCrc32(const ByteArray& data);

}
