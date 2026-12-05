#include "analysis/BitPlane.h"

#include "common/Error.h"

namespace veo {

RasterImage extractBitPlane(const RasterImage& image, int bitIndex, int channel) {
    if (bitIndex < 0 || bitIndex > 7) {
        throw StegoError("redni broj bita mora biti od 0 do 7");
    }
    if (channel != kAllChannels && (channel < 0 || channel >= image.channels)) {
        throw StegoError("nepoznat kanal slike");
    }

    RasterImage plane = image;
    size_t pixelCount = static_cast<size_t>(image.width) * image.height;
    for (size_t pixel = 0; pixel < pixelCount; pixel++) {
        for (int c = 0; c < image.channels; c++) {
            size_t index = pixel * image.channels + c;
            // za jedan kanal slika je siva
            int source = channel == kAllChannels ? c : channel;
            uint8_t sample = image.samples[pixel * image.channels + source];
            plane.samples[index] = ((sample >> bitIndex) & 1) ? 255 : 0;
        }
    }
    return plane;
}

}
