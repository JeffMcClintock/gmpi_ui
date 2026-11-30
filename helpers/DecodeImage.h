#pragma once

/*
#include "helpers/DecodeImage.h"
*/

// Decoding an image file is the one part of the software renderer that has no
// portable answer, so it lives here rather than in the backend. Every platform
// implements the same single entry point and returns the same single format:
//
//     decodeImageFile(path, DecodedImage&) -> bool
//     DecodedImage::pixels = 8-bit sRGB RGBA, straight (non-premultiplied)
//
// backends/CpuGfx.h never includes this header. Wire it up explicitly:
//
//     gmpi::cpugfx::Factory factory;
//     factory.imageDecoder = gmpi::drawing::decodeImageFile;
//
// which keeps the backend free of platform code and lets a host substitute its
// own decoder (an asset pipeline, an in-memory cache, a format we don't cover).

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "DecodedImage.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#undef  NOMINMAX
#define NOMINMAX
#include <Windows.h>
#include <wincodec.h>
#include "backends/DirectXGfx.h" // gmpi::directx::ComPtr
#endif

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#endif

// Elsewhere (e.g. Linux) there is no OS image framework, so pick whichever
// decoder the including target can actually see:
//
//   JUCE     — when the target already builds against JUCE (the SynthEdit JUCE
//              app). Preferred, so that adding libpng to the system does not
//              silently change an existing target's link requirements.
//   libpng   — the dependency-light path used by the pure CPU backend. PNG only:
//              test assets, skins, and the PNG blobs that colour-emoji fonts
//              store in CBDT/sbix. JPEG goes to helpers/DecodeJpeg.h (stb_image).
//
// Neither reads .bmp, so helpers/DecodeBmp.h takes those first.
#if !defined(_WIN32) && !defined(__APPLE__)
#include "DecodeBmp.h"
#if __has_include(<JuceHeader.h>) || __has_include(<juce_gui_basics/juce_gui_basics.h>)
#define GMPI_UI_DECODE_IMAGE_JUCE 1
#include "backends/JuceGfx.h"
#elif __has_include(<png.h>)
#define GMPI_UI_DECODE_IMAGE_LIBPNG 1
#include <png.h>
#include "DecodeJpeg.h"
#include <cstring>
#endif
#endif

namespace gmpi { namespace drawing {

// Defined when this translation unit actually has a decodeImageFile() to call.
// Not every target does — the fallbacks need JUCE or libpng headers in scope.
#if defined(_WIN32) || defined(__APPLE__) || GMPI_UI_DECODE_IMAGE_JUCE || GMPI_UI_DECODE_IMAGE_LIBPNG
#define GMPI_UI_HAVE_IMAGE_DECODER 1
#endif

#ifdef _WIN32
namespace detail {

// Shared tail of both Windows decoders: normalise whatever the decoder found
// into the one interchange format.
inline bool convertWicFrame(IWICImagingFactory* wic, IWICBitmapFrameDecode* frame, DecodedImage& returnImage);

} // namespace detail

inline bool decodeImageFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    returnImage = {};

    // Requires COM to be initialised on this thread.
    gmpi::directx::ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IWICImagingFactory), wic.put_void())) || !wic)
        return false;

    gmpi::directx::ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic->CreateDecoderFromFilename(path.wstring().c_str(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder)
        return false;

    gmpi::directx::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame)
        return false;

    return detail::convertWicFrame(wic.get(), frame.get(), returnImage);
}

// Decode from memory. Colour-emoji glyphs arrive as PNG blobs from the font,
// never as files.
inline bool decodeImageMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    returnImage = {};
    if (!data || size == 0)
        return false;

    gmpi::directx::ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IWICImagingFactory), wic.put_void())) || !wic)
        return false;

    gmpi::directx::ComPtr<IWICStream> stream;
    if (FAILED(wic->CreateStream(stream.put())) || !stream)
        return false;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size))))
        return false;

    gmpi::directx::ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnLoad,
                                            decoder.put())) || !decoder)
        return false;

    gmpi::directx::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame)
        return false;

    return detail::convertWicFrame(wic.get(), frame.get(), returnImage);
}

namespace detail {

inline bool convertWicFrame(IWICImagingFactory* wic, IWICBitmapFrameDecode* frame, DecodedImage& returnImage)
{
    // Normalise whatever the file held into our one interchange format.
    gmpi::directx::ComPtr<IWICFormatConverter> converter;
    if (FAILED(wic->CreateFormatConverter(converter.put())) || !converter)
        return false;
    if (FAILED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0.0, WICBitmapPaletteTypeCustom)))
        return false;

    UINT w{}, h{};
    if (FAILED(converter->GetSize(&w, &h)) || w == 0 || h == 0)
        return false;

    const UINT stride = w * 4;
    std::vector<uint8_t> pixels(size_t(stride) * h);
    if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data())))
        return false;

    returnImage.width = w;
    returnImage.height = h;
    returnImage.pixels = std::move(pixels);
    return true;
}

} // namespace detail
#endif // _WIN32

#ifdef __APPLE__
namespace detail {
bool convertCgImage(CGImageRef image, DecodedImage& returnImage);
} // namespace detail

inline bool decodeImageFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    returnImage = {};

    CFStringRef cfPath = CFStringCreateWithCString(kCFAllocatorDefault, path.c_str(), kCFStringEncodingUTF8);
    if (!cfPath)
        return false;
    CFURLRef url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, cfPath, kCFURLPOSIXPathStyle, false);
    CFRelease(cfPath);
    if (!url)
        return false;

    CGImageSourceRef sourceRef = CGImageSourceCreateWithURL(url, nullptr);
    CFRelease(url);
    if (!sourceRef)
        return false;

    CGImageRef image = CGImageSourceCreateImageAtIndex(sourceRef, 0, nullptr);
    CFRelease(sourceRef);
    if (!image)
        return false;

    return detail::convertCgImage(image, returnImage); // takes ownership of image
}

// Decode from memory. Colour-emoji glyphs arrive as PNG blobs from the font,
// never as files.
inline bool decodeImageMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    returnImage = {};
    if (!data || size == 0)
        return false;

    CFDataRef cfData = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, data, CFIndex(size), kCFAllocatorNull);
    if (!cfData)
        return false;

    CGImageSourceRef sourceRef = CGImageSourceCreateWithData(cfData, nullptr);
    CFRelease(cfData);
    if (!sourceRef)
        return false;

    CGImageRef image = CGImageSourceCreateImageAtIndex(sourceRef, 0, nullptr);
    CFRelease(sourceRef);
    if (!image)
        return false;

    return detail::convertCgImage(image, returnImage);
}

namespace detail {

// Draws into a known layout and un-premultiplies, since CoreGraphics has no
// straight-alpha 8-bit RGBA context. Releases `image`.
inline bool convertCgImage(CGImageRef image, DecodedImage& returnImage)
{
    const size_t w = CGImageGetWidth(image);
    const size_t h = CGImageGetHeight(image);
    if (w == 0 || h == 0)
    {
        CGImageRelease(image);
        return false;
    }

    // Draw into a known layout rather than trusting the file's own.
    std::vector<uint8_t> pixels(w * h * 4);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx = CGBitmapContextCreate(pixels.data(), w, h, 8, w * 4, colorSpace,
                                             kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(colorSpace);
    if (!ctx)
    {
        CGImageRelease(image);
        return false;
    }

    CGContextDrawImage(ctx, CGRectMake(0, 0, CGFloat(w), CGFloat(h)), image);
    CGContextRelease(ctx);
    CGImageRelease(image);

    // CoreGraphics has no straight-alpha RGBA8 context, so un-premultiply to
    // match the contract every platform here returns.
    for (size_t i = 0; i < pixels.size(); i += 4)
    {
        const uint8_t a = pixels[i + 3];
        if (a != 0 && a != 255)
        {
            for (int c = 0; c < 3; ++c)
                pixels[i + c] = static_cast<uint8_t>((std::min)(255, (pixels[i + c] * 255 + a / 2) / a));
        }
    }

    returnImage.width = static_cast<uint32_t>(w);
    returnImage.height = static_cast<uint32_t>(h);
    returnImage.pixels = std::move(pixels);
    return true;
}

} // namespace detail
#endif // __APPLE__

#if GMPI_UI_DECODE_IMAGE_JUCE
namespace detail {
bool convertJuceImage(juce::Image image, DecodedImage& returnImage);
} // namespace detail

inline bool decodeImageFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    if (decodeBmpFile(path, returnImage))
        return true;

    const juce::File file(juce::String::fromUTF8(std::filesystem::absolute(path).c_str()));
    return detail::convertJuceImage(juce::ImageFileFormat::loadFrom(file), returnImage);
}

// Decode from memory. Colour-emoji glyphs arrive as PNG blobs from the font,
// never as files.
inline bool decodeImageMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    returnImage = {};
    if (!data || size == 0)
        return false;
    if (isBmp(data, size))
        return decodeBmpMemory(data, size, returnImage);
    return detail::convertJuceImage(juce::ImageFileFormat::loadFrom(data, size), returnImage);
}

namespace detail {

inline bool convertJuceImage(juce::Image image, DecodedImage& returnImage)
{
    if (image.isNull())
        return false;

    const int w = image.getWidth();
    const int h = image.getHeight();
    if (w <= 0 || h <= 0)
        return false;

    image = image.convertedToFormat(juce::Image::ARGB);
    const juce::Image::BitmapData src(image, juce::Image::BitmapData::readOnly);

    std::vector<uint8_t> pixels(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            // getPixelColour un-premultiplies for us.
            const auto c = src.getPixelColour(x, y);
            uint8_t* d = pixels.data() + (size_t(y) * w + x) * 4;
            d[0] = c.getRed();
            d[1] = c.getGreen();
            d[2] = c.getBlue();
            d[3] = c.getAlpha();
        }
    }

    returnImage.width = static_cast<uint32_t>(w);
    returnImage.height = static_cast<uint32_t>(h);
    returnImage.pixels = std::move(pixels);
    return true;
}

} // namespace detail
#endif // GMPI_UI_DECODE_IMAGE_JUCE

#if GMPI_UI_DECODE_IMAGE_LIBPNG
namespace detail {

// libpng's "simplified API" (1.6+) already lands on exactly the interchange
// format: PNG_FORMAT_RGBA is 8-bit sRGB with straight alpha, and libpng applies
// whatever gAMA/sRGB/tRNS chunks the file carries and expands palettes and
// 16-bit samples on the way. So there is no conversion pass here — unlike the
// WIC, ImageIO and JUCE paths, which each land somewhere else first.
inline bool finishPngRead(png_image& image, DecodedImage& returnImage)
{
    image.format = PNG_FORMAT_RGBA;

    if (image.width == 0 || image.height == 0)
    {
        png_image_free(&image);
        return false;
    }

    const uint32_t width = image.width;
    const uint32_t height = image.height;
    std::vector<uint8_t> pixels(PNG_IMAGE_SIZE(image));

    // row_stride 0 means "tightly packed", which is what DecodedImage wants.
    if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr))
    {
        png_image_free(&image);
        return false;
    }
    png_image_free(&image); // idempotent; finish_read already released on success

    returnImage.width = width;
    returnImage.height = height;
    returnImage.pixels = std::move(pixels);
    return true;
}

inline void initPngImage(png_image& image)
{
    std::memset(&image, 0, sizeof image);
    image.version = PNG_IMAGE_VERSION;
}

} // namespace detail

inline bool decodeImageFile(const std::filesystem::path& path, DecodedImage& returnImage)
{
    if (decodeBmpFile(path, returnImage) || decodeJpegFile(path, returnImage))
        return true;

    png_image image;
    detail::initPngImage(image);
    if (!png_image_begin_read_from_file(&image, path.c_str()))
        return false;

    return detail::finishPngRead(image, returnImage);
}

// Decode from memory. Colour-emoji glyphs arrive as PNG blobs from the font,
// never as files.
inline bool decodeImageMemory(const uint8_t* data, size_t size, DecodedImage& returnImage)
{
    returnImage = {};
    if (!data || size == 0)
        return false;
    if (isBmp(data, size))
        return decodeBmpMemory(data, size, returnImage);
    if (isJpeg(data, size))
        return decodeJpegMemory(data, size, returnImage);

    png_image image;
    detail::initPngImage(image);
    if (!png_image_begin_read_from_memory(&image, data, size))
        return false;

    return detail::finishPngRead(image, returnImage);
}
#endif // GMPI_UI_DECODE_IMAGE_LIBPNG

}} // namespace gmpi::drawing
