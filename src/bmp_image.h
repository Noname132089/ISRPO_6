#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

struct Pixel {
    std::uint8_t blue;
    std::uint8_t green;
    std::uint8_t red;
};

class BmpImage {
public:
    static constexpr std::uint16_t kBitDepth = 24;

    bool Load(const std::filesystem::path& path);

    bool Save(const std::filesystem::path& path) const;

    std::uint32_t Width() const {
        return width_;
    }

    std::uint32_t Height() const {
        return height_;
    }

    Pixel& At(std::uint32_t x, std::uint32_t y);

    const Pixel& At(std::uint32_t x, std::uint32_t y) const;

private:
    std::size_t Index(std::uint32_t x, std::uint32_t y) const;

    bool WriteFile(const std::filesystem::path& path) const;

    std::uint32_t width_ = 0;
    std::uint32_t height_ = 0;

    std::vector<Pixel> pixels_;
};
