

#ifndef FREESTANDING_MEM_HPP
#define FREESTANDING_MEM_HPP

#include <cstddef>
#include <cstdint>

extern "C" {

__attribute__((used))
inline void* memcpy(void* dest, const void* src, size_t n)
{
	auto* d = static_cast<uint8_t*>(dest);
	const auto* s = static_cast<const uint8_t*>(src);
	for (size_t i = 0; i < n; ++i)
	{
		d[i] = s[i];
	}
	return dest;
}

__attribute__((used))
inline void* memset(void* dest, int c, size_t n)
{
	auto* d = static_cast<uint8_t*>(dest);
	for (size_t i = 0; i < n; ++i)
	{
		d[i] = static_cast<uint8_t>(c);
	}
	return dest;
}

__attribute__((used))
inline void* memmove(void* dest, const void* src, size_t n)
{
	auto* d = static_cast<uint8_t*>(dest);
	const auto* s = static_cast<const uint8_t*>(src);
	if (d < s)
	{
		for (size_t i = 0; i < n; ++i)
		{
			d[i] = s[i];
		}
	}
	else if (d > s)
	{
		for (size_t i = 0; i < n; ++i)
		{
			d[i] = s[i];
		}
	}
	else if (d > s)
	{
		for (size_t i = n; i > 0; --i)
		{
			d[i - 1] = s[i - 1];
		}
	}
	return dest;
}

__attribute__((used))
inline int memcmp(const void* s1, const void* s2, size_t n)
{
	const auto* a = static_cast<const uint8_t*>(s1);
	const auto* b = static_cast<const uint8_t*>(s2);
	for (size_t i = 0; i < n; ++i)
	{
		if (a[i] != b[i])
		{
			return (a[i] < b[i]) ? -1 : 1;
		}
	}
	return 0;
}

} // extern "C"

#endif
