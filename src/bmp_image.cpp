#include "bmp_image.h"

#include <array>
#include <cassert>
#include <fstream>
#include <iostream>
#include <limits>
#include <system_error>
#include <utility>

namespace {

using Byte = std::uint8_t;

constexpr std::size_t kFileHeaderSize = 14;
constexpr std::size_t kInfoHeaderSize = 40;
constexpr std::uint32_t kHeaderSize = kFileHeaderSize + kInfoHeaderSize;
constexpr std::uint32_t kBiRgb = 0;

static_assert(sizeof(Pixel) == 3, "BMP pixels must occupy three bytes");

std::uint16_t Read16(const Byte* bytes) {
    return bytes[0] | (static_cast<std::uint16_t>(bytes[1]) << 8);
}

std::uint32_t Read32(const Byte* bytes) {
    return Read16(bytes) | (static_cast<std::uint32_t>(Read16(bytes + 2)) << 16);
}

void Write16(Byte* bytes, std::uint16_t value) {
    bytes[0] = static_cast<Byte>(value);
    bytes[1] = static_cast<Byte>(value >> 8);
}

void Write32(Byte* bytes, std::uint32_t value) {
    Write16(bytes, static_cast<std::uint16_t>(value));
    Write16(bytes + 2, static_cast<std::uint16_t>(value >> 16));
}

struct RowLayout {
    explicit RowLayout(std::uint32_t width)
        : data_size(static_cast<std::uint64_t>(width) * sizeof(Pixel)),
          padding((4 - data_size % 4) % 4) {}

    std::uint64_t PixelDataSize(std::uint32_t height) const {
        return (data_size + padding) * height;
    }

    std::uint64_t data_size;
    std::uint64_t padding;
};

bool FileError(const char* message, const std::filesystem::path& path) {
    std::cerr << "Error: " << message << ": " << path << '\n';

    return false;
}

}

std::size_t BmpImage::Index(std::uint32_t x, std::uint32_t y) const {
    assert(x < width_ && y < height_);

    return static_cast<std::size_t>(y) * width_ + x;
}

Pixel& BmpImage::At(std::uint32_t x, std::uint32_t y) {
    return pixels_[Index(x, y)];
}

const Pixel& BmpImage::At(std::uint32_t x, std::uint32_t y) const {
    return pixels_[Index(x, y)];
}

bool BmpImage::Load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);

    if (!file.is_open()) {
        return FileError("Cannot open BMP file for reading", path);
    }

    std::array<Byte, kFileHeaderSize> file_header{};
    std::array<Byte, kInfoHeaderSize> info_header{};

    if (!file.read(reinterpret_cast<char*>(file_header.data()), file_header.size()) ||
        !file.read(reinterpret_cast<char*>(info_header.data()), info_header.size())) {
        return FileError("Incomplete BMP header", path);
    }

    if (file_header[0] != 'B' || file_header[1] != 'M') {
        return FileError("Invalid BMP signature", path);
    }

    if (Read32(info_header.data()) != kInfoHeaderSize ||
        Read16(info_header.data() + 12) != 1 ||
        Read16(info_header.data() + 14) != kBitDepth ||
        Read32(info_header.data() + 16) != kBiRgb) {
        return FileError("Expected an uncompressed 24-bit BMP with BITMAPINFOHEADER", path);
    }

    const std::uint32_t width = Read32(info_header.data() + 4);
    const std::uint32_t raw_height = Read32(info_header.data() + 8);

    constexpr std::uint32_t kMaxDimension = std::numeric_limits<std::int32_t>::max();

    const bool top_down = raw_height > kMaxDimension;
    const std::uint32_t height = top_down ? std::uint32_t{0} - raw_height : raw_height;

    if (width == 0 || width > kMaxDimension || height == 0 || height > kMaxDimension) {
        return FileError("Invalid BMP dimensions", path);
    }

    const std::uint32_t pixel_offset = Read32(file_header.data() + 10);

    if (pixel_offset < kHeaderSize) {
        return FileError("Invalid BMP pixel offset", path);
    }

    const RowLayout row(width);
    const std::uint64_t pixel_end = pixel_offset + row.PixelDataSize(height);
    const std::uint32_t declared_size = Read32(file_header.data() + 2);

    file.seekg(0, std::ios::end);

    const std::streamoff actual_size = file.tellg();

    if (actual_size < 0 || pixel_end > declared_size ||
        declared_size > static_cast<std::uint64_t>(actual_size)) {
        return FileError("Invalid BMP file size or incomplete pixel data", path);
    }

    if (!file.seekg(pixel_offset, std::ios::beg)) {
        return FileError("Cannot seek to BMP pixel data", path);
    }

    BmpImage image;
    image.width_ = width;
    image.height_ = height;
    image.pixels_.resize(static_cast<std::size_t>(width) * height);

    char padding[3];

    for (std::uint32_t file_row = 0; file_row < height; ++file_row) {
        const std::uint32_t y = top_down ? file_row : height - 1 - file_row;
        auto* pixels = reinterpret_cast<char*>(&image.At(0, y));

        if (!file.read(pixels, static_cast<std::streamsize>(row.data_size)) ||
            !file.read(padding, static_cast<std::streamsize>(row.padding))) {
            return FileError("Cannot read a complete BMP pixel row", path);
        }
    }

    *this = std::move(image);

    return true;
}

bool BmpImage::Save(const std::filesystem::path& path) const {
    if (pixels_.empty()) {
        return FileError("No BMP image to save", path);
    }

    auto temporary_dir = path;
    temporary_dir += ".tmp";

    const auto temporary_file = temporary_dir / "image.bmp";
    std::error_code error;

    if (!std::filesystem::create_directory(temporary_dir, error)) {
        return FileError("Cannot open BMP file for writing", path);
    }

    bool saved = WriteFile(temporary_file);

    if (saved) {
        std::filesystem::rename(temporary_file, path, error);

        if (error) {
            saved = FileError("Cannot replace the output BMP file", path);
        }
    }

    if (!saved) {
        std::filesystem::remove(temporary_file, error);
    }

    std::filesystem::remove(temporary_dir, error);

    return saved;
}

bool BmpImage::WriteFile(const std::filesystem::path& path) const {
    const RowLayout row(width_);
    const std::uint64_t pixel_size = row.PixelDataSize(height_);

    if (kHeaderSize + pixel_size > std::numeric_limits<std::uint32_t>::max()) {
        return FileError("Image is too large to save as BMP", path);
    }

    std::ofstream file(path, std::ios::binary);

    if (!file.is_open()) {
        return FileError("Cannot open BMP file for writing", path);
    }

    std::array<Byte, kFileHeaderSize> file_header{};
    file_header[0] = 'B';
    file_header[1] = 'M';
    Write32(file_header.data() + 2, static_cast<std::uint32_t>(kHeaderSize + pixel_size));
    Write32(file_header.data() + 10, kHeaderSize);

    std::array<Byte, kInfoHeaderSize> info_header{};
    Write32(info_header.data(), kInfoHeaderSize);
    Write32(info_header.data() + 4, width_);
    Write32(info_header.data() + 8, height_);
    Write16(info_header.data() + 12, 1);
    Write16(info_header.data() + 14, kBitDepth);
    Write32(info_header.data() + 20, static_cast<std::uint32_t>(pixel_size));

    file.write(reinterpret_cast<const char*>(file_header.data()), file_header.size());
    file.write(reinterpret_cast<const char*>(info_header.data()), info_header.size());

    const std::array<char, 3> padding{};

    for (std::uint32_t y = height_; y > 0 && file; --y) {
        const auto* pixels = reinterpret_cast<const char*>(&At(0, y - 1));

        file.write(pixels, static_cast<std::streamsize>(row.data_size));
        file.write(padding.data(), static_cast<std::streamsize>(row.padding));
    }

    file.close();

    if (!file) {
        return FileError("Cannot write BMP file", path);
    }

    return true;
}
