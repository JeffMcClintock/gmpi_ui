#pragma once

/*
#include "helpers/DecodeBmp.h"
*/

// A .bmp decoder with no dependencies, for platforms whose image library has none (Linux).
// Pixel-for-pixel what WIC gives: 1/4/8-bit palette, RLE4/RLE8, 16/24/32-bit, bitfields, top-down.

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "DecodedImage.h"

namespace gmpi { namespace drawing {

inline bool isBmp(const uint8_t* data, size_t size)
{
    return data && size >= 26 && data[0] == 'B' && data[1] == 'M';
}

namespace detail {

inline uint32_t bmpU16(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8); }
inline uint32_t bmpU32(const uint8_t* p) { return bmpU16(p) | (bmpU16(p + 2) << 16); }

// One colour channel of a 16/32-bit pixel, widened to 8 bits by repeating its bits.
struct BmpChannel
{
    uint32_t mask{};
    int shift{};
    int bits{};

    BmpChannel(uint32_t m = 0) : mask(m)
    {
        if (!m)
            return;
        while (!((m >> shift) & 1))
            ++shift;
        while (bits < 32 - shift && ((m >> (shift + bits)) & 1))
            ++bits;
    }

    uint8_t get(uint32_t pixel) const
    {
        if (!bits)
            return 0;
        uint32_t v = (pixel & mask) >> shift;
        if (bits >= 8)
            return uint8_t(v >> (bits - 8));

        v <<= 8 - bits;
        for (int filled = bits; filled < 8; filled += bits)
            v |= v >> filled;
        return uint8_t(v);
    }
};

inline constexpr uint16_t bmpUnwritten = 256; // a pixel the RLE stream skipped: black

// RLE4/RLE8 -> one palette index per pixel, rows bottom-up as stored.
inline bool bmpUnRle(const uint8_t* src, size_t size, bool rle4, uint32_t w, uint32_t h, std::vector<uint16_t>& indices)
{
    indices.assign(size_t(w) * h, bmpUnwritten);

    uint32_t x = 0, y = 0;
    auto put = [&](uint8_t v)
    {
        if (x < w && y < h)
            indices[size_t(y) * w + x] = v;
        ++x;
    };

    size_t pos = 0;
    while (pos + 2 <= size)
    {
        const uint8_t count = src[pos], value = src[pos + 1];
        pos += 2;

        if (count) // run
        {
            for (uint32_t i = 0; i < count; ++i)
                put(rle4 ? ((i & 1) ? (value & 15) : (value >> 4)) : value);
        }
        else if (value == 0) // end of line
        {
            x = 0;
            ++y;
        }
        else if (value == 1) // end of bitmap
        {
            break;
        }
        else if (value == 2) // skip
        {
            if (pos + 2 > size)
                return false;
            x += src[pos];
            y += src[pos + 1];
            pos += 2;
        }
        else // literal pixels, padded to 16 bits
        {
            const size_t bytes = rle4 ? (size_t(value) + 1) / 2 : value;
            if (pos + bytes > size)
                return false;
            for (uint32_t i = 0; i < value; ++i)
                put(rle4 ? ((i & 1) ? (src[pos + i / 2] & 15) : (src[pos + i / 2] >> 4)) : src[pos + i]);
            pos += (bytes + 1) & ~size_t(1);
        }
    }
    return true;
}

} // namespace detail

inline bool decodeBmpMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    using detail::bmpU16;
    using detail::bmpU32;

    returnImage = {};
    if (!isBmp(data, size))
        return false;

    const size_t fileHeader = 14;
    const size_t headerSize = bmpU32(data + fileHeader);
    const bool coreHeader = headerSize == 12; // OS/2 1.x
    if ((!coreHeader && headerSize < 40) || headerSize > size - fileHeader)
        return false;

    enum { compRgb = 0, compRle8 = 1, compRle4 = 2, compBitfields = 3 };

    int64_t width{}, height{};
    uint32_t bpp{}, compression = compRgb, coloursUsed{};
    if (coreHeader)
    {
        width = bmpU16(data + 18);
        height = bmpU16(data + 20);
        bpp = bmpU16(data + 24);
    }
    else
    {
        width = int32_t(bmpU32(data + 18));
        height = int32_t(bmpU32(data + 22));
        bpp = bmpU16(data + 28);
        compression = bmpU32(data + 30);
        coloursUsed = bmpU32(data + 46);
    }

    const bool topDown = height < 0;
    if (topDown)
        height = -height;
    if (width <= 0 || height <= 0 || width > 32767 || height > 32767)
        return false;

    const bool rle = compression == compRle8 || compression == compRle4;
    const bool bitfields = compression == compBitfields;
    switch (compression)
    {
    case compRgb:
        if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32)
            return false;
        break;
    case compRle8:
        if (bpp != 8 || topDown)
            return false;
        break;
    case compRle4:
        if (bpp != 4 || topDown)
            return false;
        break;
    case compBitfields:
        if (bpp != 16 && bpp != 32)
            return false;
        break;
    default: // embedded JPEG/PNG
        return false;
    }

    // Masks sit at the same file offset whether they follow a 40-byte header or belong to a V4/V5 one.
    detail::BmpChannel red, green, blue;
    bool hasAlpha{};
    if (bitfields)
    {
        if (size < 66)
            return false;
        red = bmpU32(data + 54);
        green = bmpU32(data + 58);
        blue = bmpU32(data + 62);

        // Like WIC, alpha only from a V4/V5 header in the plain BGRA layout.
        hasAlpha = bpp == 32 && headerSize >= 108 && bmpU32(data + 66) == 0xFF000000
            && red.mask == 0x00FF0000 && green.mask == 0x0000FF00 && blue.mask == 0x000000FF;
    }
    else if (bpp == 16)
    {
        red = 0x7C00;
        green = 0x03E0;
        blue = 0x001F;
    }
    else if (bpp == 32) // the 4th byte of plain BI_RGB is padding, not alpha
    {
        red = 0x00FF0000;
        green = 0x0000FF00;
        blue = 0x000000FF;
    }

    size_t paletteOffset = fileHeader + headerSize;
    if (headerSize == 40 && bitfields)
        paletteOffset += 12;
    if (paletteOffset > size)
        return false;

    size_t pixelOffset = bmpU32(data + 10);
    const bool pixelOffsetValid = pixelOffset >= paletteOffset && pixelOffset <= size;

    uint8_t palette[257][3]{}; // RGB, then bmpUnwritten
    size_t paletteEnd = paletteOffset;
    if (bpp <= 8)
    {
        // The palette may be shorter than its declared size: it stops where the pixels start.
        const size_t entrySize = coreHeader ? 3 : 4;
        const size_t room = ((pixelOffsetValid ? pixelOffset : size) - paletteOffset) / entrySize;
        size_t count = size_t(1) << bpp;
        if (coloursUsed && coloursUsed < count)
            count = coloursUsed;
        if (count > room)
            count = room;

        for (size_t i = 0; i < count; ++i)
        {
            const uint8_t* p = data + paletteOffset + i * entrySize;
            palette[i][0] = p[2];
            palette[i][1] = p[1];
            palette[i][2] = p[0];
        }
        paletteEnd += count * entrySize;
    }

    if (!pixelOffsetValid)
        pixelOffset = paletteEnd;

    const uint32_t w = uint32_t(width), h = uint32_t(height);
    const size_t rowBytes = ((size_t(w) * bpp + 31) / 32) * 4;

    std::vector<uint16_t> indices;
    if (rle)
    {
        if (!detail::bmpUnRle(data + pixelOffset, size - pixelOffset, compression == compRle4, w, h, indices))
            return false;
    }
    else if (size_t(h - 1) * rowBytes + (size_t(w) * bpp + 7) / 8 > size - pixelOffset)
    {
        return false; // truncated
    }

    std::vector<uint8_t> pixels(size_t(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y)
    {
        const size_t srcRow = topDown ? y : h - 1 - y;
        const uint8_t* src = rle ? nullptr : data + pixelOffset + srcRow * rowBytes;
        uint8_t* dst = pixels.data() + size_t(y) * w * 4;

        for (uint32_t x = 0; x < w; ++x, dst += 4)
        {
            dst[3] = 255;
            if (bpp <= 8)
            {
                uint32_t index{};
                if (rle)
                    index = indices[srcRow * w + x];
                else if (bpp == 8)
                    index = src[x];
                else if (bpp == 4)
                    index = (x & 1) ? (src[x >> 1] & 15) : (src[x >> 1] >> 4);
                else
                    index = (src[x >> 3] >> (7 - (x & 7))) & 1;

                dst[0] = palette[index][0];
                dst[1] = palette[index][1];
                dst[2] = palette[index][2];
            }
            else if (bpp == 24)
            {
                dst[0] = src[x * 3 + 2];
                dst[1] = src[x * 3 + 1];
                dst[2] = src[x * 3];
            }
            else
            {
                const uint32_t pixel = bpp == 16 ? bmpU16(src + x * 2) : bmpU32(src + x * 4);
                dst[0] = red.get(pixel);
                dst[1] = green.get(pixel);
                dst[2] = blue.get(pixel);
                if (hasAlpha)
                    dst[3] = uint8_t(pixel >> 24);
            }
        }
    }

    returnImage.width = w;
    returnImage.height = h;
    returnImage.pixels = std::move(pixels);
    return true;
}

// False without reading further when the file is not a .bmp.
inline bool decodeBmpFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    returnImage = {};

    std::ifstream file(path, std::ios::binary);
    char magic[2]{};
    if (!file.read(magic, 2) || magic[0] != 'B' || magic[1] != 'M')
        return false;

    file.seekg(0);
    const std::vector<uint8_t> bytes{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    return decodeBmpMemory(bytes.data(), bytes.size(), returnImage);
}

}} // namespace gmpi::drawing
