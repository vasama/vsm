#pragma once

#include <vsm/memory.hpp>
#include <vsm/sanitizer/address.h>

#if vsm_has_address_sanitizer

vsm_no_sanitize_address
void vsm_memswap_no_sanitize_address(void* lhs, void const* rhs, size_t size);

template<size_t Size>
void vsm_memswap_constant_no_sanitize_address(void* const lhs, void const* const rhs)
{
	vsm_memswap_no_sanitize_address(lhs, rhs, Size);
}

#else
#	define vsm_memswap_no_sanitize_address vsm::memswap
#	define vsm_memswap_constant_no_sanitize_address vsm::memswap_constant
#endif
