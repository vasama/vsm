#pragma once

#include <vsm/platform.h>

#include <cstddef>

#if vsm_stdlib_libstdcxx
#	define vsm_detail_enter_std \
		namespace std _GLIBCXX_VISIBILITY(default) { _GLIBCXX_BEGIN_NAMESPACE_VERSION

#	define vsm_detail_leave_std _GLIBCXX_END_NAMESPACE_VERSION }

#	ifdef _GLIBCXX_DEBUG
#		define vsm_detail_enter_libstdcxx_debug inline namespace __debug {
#		define vsm_detail_leave_libstdcxx_debug }
#	endif
#elif vsm_stdlib_libcxx
#	define vsm_detail_enter_std _LIBCPP_BEGIN_NAMESPACE_STD
#	define vsm_detail_leave_std _LIBCPP_END_NAMESPACE_STD
#elif vsm_stdlib_msstl
#	define vsm_detail_enter_std namespace std {
#	define vsm_detail_leave_std }
#else
#	error unsupported standard library implementation
#endif

#ifndef vsm_detail_enter_libstdcxx_debug
#	define vsm_detail_enter_libstdcxx_debug
#	define vsm_detail_leave_libstdcxx_debug
#endif

// NOLINTBEGIN(bugprone-std-namespace-modification)

vsm_detail_enter_std

vsm_detail_enter_libstdcxx_debug

template<typename T, typename Allocator>
class vector;

template<typename Key, typename Compare, typename Allocator>
class set;

template<typename Key, typename Compare, typename Allocator>
class multiset;

template<typename Key, typename T, typename Compare, typename Allocator>
class map;

template<typename Key, typename T, typename Compare, typename Allocator>
class multimap;

vsm_detail_leave_libstdcxx_debug

template<typename T>
class optional;

template<typename... Ts>
class variant;

template<typename T, size_t Capacity>
class inplace_vector;

template<typename Key, typename Compare, typename KeyContainer>
class flat_set;

template<typename Key, typename Compare, typename KeyContainer>
class flat_multiset;

template<typename Key, typename T, typename Compare, typename KeyContainer, typename MappedContainer>
class flat_map;

template<typename Key, typename T, typename Compare, typename KeyContainer, typename MappedContainer>
class flat_multimap;

vsm_detail_leave_std

// NOLINTEND(bugprone-std-namespace-modification)
