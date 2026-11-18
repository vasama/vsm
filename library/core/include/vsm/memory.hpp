#pragma once

#include <vsm/assert.h>
#include <vsm/platform.h>

#include <bit>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vsm {
namespace detail {

#if vsm_arch_x86
inline constexpr size_t _memswap_inline_threshold = 64;
#else
inline constexpr size_t _memswap_inline_threshold = 32;
#endif

void _memswap(
	unsigned char* vsm_restrict lhs,
	unsigned char* vsm_restrict rhs,
	size_t size) noexcept;

template<size_t Size>
inline vsm_always_inline void _memswap_constant_1(
	unsigned char* const lhs,
	unsigned char* const rhs) noexcept
{
	unsigned char tmp[Size];
	std::memcpy(tmp, lhs, Size);
	std::memcpy(lhs, rhs, Size);
	std::memcpy(rhs, tmp, Size);
}

template<size_t Size>
inline vsm_always_inline void _memswap_constant(
	unsigned char* const lhs,
	unsigned char* const rhs) noexcept
{
	static_assert(Size != 0);

	constexpr size_t block_size = std::bit_floor(Size);
	_memswap_constant_1<block_size>(lhs, rhs);

	if constexpr (Size > block_size)
	{
		_memswap_constant<Size - block_size>(lhs + block_size, rhs + block_size);
	}
}

template<size_t BlockSize>
inline vsm_always_inline void _memswap_inline_1(
	unsigned char* lhs,
	unsigned char* rhs,
	size_t size) noexcept
{
	if (size & BlockSize)
	{
		_memswap_constant_1<BlockSize>(lhs, rhs);

		lhs += BlockSize;
		rhs += BlockSize;
	}

	if constexpr (BlockSize != 1)
	{
		_memswap_inline_1<BlockSize / 2>(lhs, rhs, size);
	}
}

inline void _memswap_inline(
	unsigned char* const lhs,
	unsigned char* const rhs,
	size_t const size) noexcept
{
	_memswap_inline_1<_memswap_inline_threshold / 2>(lhs, rhs, size);
}

} // namespace detail

[[nodiscard]] inline bool overlapping(
	void const* const lhs_ptr,
	size_t const lhs_size,
	void const* const rhs_ptr,
	size_t const rhs_size) noexcept
{
	uintptr_t const lhs_beg = reinterpret_cast<uintptr_t>(lhs_ptr);
	uintptr_t const lhs_end = lhs_beg + lhs_size;

	uintptr_t const rhs_beg = reinterpret_cast<uintptr_t>(rhs_ptr);
	uintptr_t const rhs_end = rhs_beg + rhs_size;

	return lhs_beg < rhs_end && rhs_beg < lhs_end;
}

[[nodiscard]] inline size_t memalignment(void* const ptr)
{
	return reinterpret_cast<uintptr_t>(ptr) & ~reinterpret_cast<uintptr_t>(ptr) + 1;
}

template<size_t Size>
inline vsm_always_inline void memswap_constant(void* const lhs, void* const rhs)
{
	if constexpr (Size != 0)
	{
		vsm_assert_slow(!overlapping(lhs, Size, rhs, Size));

		auto const lhs_typed = reinterpret_cast<unsigned char*>(lhs);
		auto const rhs_typed = reinterpret_cast<unsigned char*>(rhs);

		if constexpr (Size >= detail::_memswap_inline_threshold)
		{
			detail::_memswap(lhs_typed, rhs_typed, Size);
		}
		else
		{
			detail::_memswap_constant<Size>(lhs_typed, rhs_typed);
		}
	}
}

inline vsm_always_inline void memswap(void* const lhs, void* const rhs, size_t const size)
{
	vsm_assert_slow(!overlapping(lhs, size, rhs, size));

	auto const lhs_typed = reinterpret_cast<unsigned char*>(lhs);
	auto const rhs_typed = reinterpret_cast<unsigned char*>(rhs);

	if (size >= detail::_memswap_inline_threshold)
	{
		detail::_memswap(lhs_typed, rhs_typed, size);
	}
	else
	{
		detail::_memswap_inline(lhs_typed, rhs_typed, size);
	}
}

} // namespace vsm
