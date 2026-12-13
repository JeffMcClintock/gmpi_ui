#pragma once
/*
#include "helpers/unicode_conversion.h"

using namespace JmUnicodeConversions;
*/

#include <string>
#include <string_view>
#include <assert.h>
#include <stdint.h>
#if defined(_WIN32)
#undef  WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#undef  NOMINMAX
#define NOMINMAX
#include "windows.h"
#endif

namespace gmpi::unicode
{
inline std::string to_utf8(std::wstring_view text)
{
    std::string res;

#if defined(_WIN32)
    const size_t size = WideCharToMultiByte(
		CP_UTF8,
		0,
		text.data(),
		static_cast<int>(text.size()),
		0,
		0,
		NULL,
		NULL
	);
    
	res.resize(size);

	WideCharToMultiByte(
		CP_UTF8,
		0,
		text.data(),
		static_cast<int>(text.size()),
		const_cast<LPSTR>(res.data()),
		static_cast<int>(size),
		NULL,
		NULL
	);
#else
	// By hand, not wcstombs(): that follows the host's locale, and fails on any non-ASCII
	// character where the locale is not UTF-8. wchar_t is a whole code point here.
	for (const wchar_t wc : text)
	{
		auto c = static_cast<uint32_t>(wc);
		if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
			c = 0xFFFD; // not a character: the replacement character

		if (c < 0x80)
		{
			res += static_cast<char>(c);
		}
		else if (c < 0x800)
		{
			res += static_cast<char>(0xC0 | (c >> 6));
			res += static_cast<char>(0x80 | (c & 0x3F));
		}
		else if (c < 0x10000)
		{
			res += static_cast<char>(0xE0 | (c >> 12));
			res += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
			res += static_cast<char>(0x80 | (c & 0x3F));
		}
		else
		{
			res += static_cast<char>(0xF0 | (c >> 18));
			res += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
			res += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
			res += static_cast<char>(0x80 | (c & 0x3F));
		}
	}
#endif

    return res;
}

inline std::wstring to_wide(std::string_view utf8)
{
	std::wstring res;

#if defined(_WIN32)
	const size_t size = MultiByteToWideChar(
		CP_UTF8,
		0,
		utf8.data(),
		static_cast<int>(utf8.size()),
		0,
		0
	);

	res.resize(size);

	MultiByteToWideChar(
		CP_UTF8,
		0,
		utf8.data(),
		static_cast<int>(utf8.size()),
		const_cast<LPWSTR>(res.data()),
		static_cast<int>(size)
	);
#else
	// By hand, not mbstowcs(): that follows the host's locale, and fails on any non-ASCII
	// byte where the locale is not UTF-8. Bytes that are not UTF-8 become the replacement character.
	const auto* p = reinterpret_cast<const unsigned char*>(utf8.data());
	const auto* const end = p + utf8.size();
	while (p < end)
	{
		const uint32_t lead = *p++;
		int extra = 0;
		uint32_t c = lead;
		uint32_t smallest = 0;

		if (lead >= 0xF0 && lead <= 0xF4)      { extra = 3; c = lead & 0x07; smallest = 0x10000; }
		else if (lead >= 0xE0 && lead <= 0xEF) { extra = 2; c = lead & 0x0F; smallest = 0x800; }
		else if (lead >= 0xC2 && lead <= 0xDF) { extra = 1; c = lead & 0x1F; smallest = 0x80; }
		else if (lead >= 0x80)                 { res += static_cast<wchar_t>(0xFFFD); continue; }

		bool ok = true;
		for (int i = 0; i < extra; ++i)
		{
			if (p >= end || (*p & 0xC0) != 0x80)
			{
				ok = false;
				break;
			}
			c = (c << 6) | (*p++ & 0x3F);
		}

		if (!ok || c < smallest || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
			c = 0xFFFD;

		res += static_cast<wchar_t>(c);
	}
#endif

    return res;
}
}
