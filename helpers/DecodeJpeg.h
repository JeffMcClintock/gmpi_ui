#pragma once

/*
#include "helpers/DecodeJpeg.h"
*/

// JPEG via stb_image, for platforms whose image library has none (Linux with libpng).
// stb_image is compiled into the including translation unit: JPEG only, nothing exported.
// 3rdparty/stb_image.h is v2.34, unmodified, from github.com/nothings/stb @ 1da9ade.

#include <climits>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "DecodedImage.h"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#include "3rdparty/stb_image.h"

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace gmpi { namespace drawing {

inline bool isJpeg(const uint8_t* data, size_t size)
{
    return data && size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF;
}

inline bool decodeJpegMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    returnImage = {};
    if (!isJpeg(data, size) || size > size_t(INT_MAX))
        return false;

    int width{}, height{}, channels{};
    const std::unique_ptr<stbi_uc, void (*)(void*)> rgba(
        stbi_load_from_memory(data, int(size), &width, &height, &channels, 4), stbi_image_free);
    if (!rgba || width <= 0 || height <= 0)
        return false;

    returnImage.width = uint32_t(width);
    returnImage.height = uint32_t(height);
    returnImage.pixels.assign(rgba.get(), rgba.get() + size_t(width) * height * 4);
    return true;
}

// False without reading further when the file is not a JPEG.
inline bool decodeJpegFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    returnImage = {};

    std::ifstream file(path, std::ios::binary);
    uint8_t magic[3]{};
    if (!file.read(reinterpret_cast<char*>(magic), 3) || !isJpeg(magic, 3))
        return false;

    file.seekg(0);
    const std::vector<uint8_t> bytes{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    return decodeJpegMemory(bytes.data(), bytes.size(), returnImage);
}

}} // namespace gmpi::drawing
