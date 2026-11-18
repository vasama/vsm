#pragma once

#if __SANITIZE_ADDRESS__
#	define vsm_has_address_sanitizer 1
#else
#	ifdef __has_feature
#		if __has_feature(address_sanitizer)
#			define vsm_has_address_sanitizer 1
#		else
#			define vsm_has_address_sanitizer 0
#		endif
#	else
#		define vsm_has_address_sanitizer 0
#	endif
#endif

#if vsm_has_address_sanitizer
#	include <vsm/detail/sanitizer/address.h>
#else
#	define vsm_no_sanitize_address

#	if __cplusplus
#		define vsm_detail_no_sanitize_std std::
#	else
#		define vsm_detail_no_sanitize_std
#	endif

#	define vsm_memcpy_no_sanitize_address vsm_detail_no_sanitize_std memcpy
#	define vsm_memset_no_sanitize_address vsm_detail_no_sanitize_std memset
#	define vsm_memmove_no_sanitize_address vsm_detail_no_sanitize_std memmove
#endif
