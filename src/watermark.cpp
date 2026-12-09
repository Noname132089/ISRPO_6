#include "watermark.h"

namespace {

std::uint8_t BlendChannel(std::uint8_t original, std::uint8_t mark) {
    const int sum = static_cast<int>(original) + mark;

    return static_cast<std::uint8_t>(sum / 2);
}

}

bool ApplyWatermark(BmpImage& image, const BmpImage& mark) {
    if (image.Width() != mark.Width() || image.Height() != mark.Height()) {
        return false;
    }

    for (std::uint32_t y = 0; y < image.Height(); ++y) {
        for (std::uint32_t x = 0; x < image.Width(); ++x) {
            Pixel& original = image.At(x, y);
            const Pixel& overlay = mark.At(x, y);

            original = {
                BlendChannel(original.blue, overlay.blue),
                BlendChannel(original.green, overlay.green),
                BlendChannel(original.red, overlay.red),
            };
        }
    }

    return true;
}
