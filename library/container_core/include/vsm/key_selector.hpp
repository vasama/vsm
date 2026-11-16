#pragma once

#include <vsm/array_view.hpp>
#include <vsm/assert.h>
#include <vsm/concepts.hpp>
#include <vsm/standard.hpp>
#include <vsm/tag_invoke.hpp>

#include <array>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

// NOLINTBEGIN(bugprone-return-const-ref-from-parameter)

namespace vsm {
namespace detail {

// NOLINTBEGIN(modernize-type-traits))

template<typename T, size_t I>
concept tuple_like_2 = requires (T& tuple)
{
	typename std::tuple_element<I, T>::type;
	{ get<I>(tuple) } -> vsm::any_ref_of<typename std::tuple_element<I, T>::type>;
};

template<typename T, size_t... Is>
void tuple_like_1(std::index_sequence<Is...>)
	requires (tuple_like_2<T, Is> && ...);

template<typename T>
concept tuple_like = requires
{
	requires std::unsigned_integral<decltype(std::tuple_size<T>::value)>;
	detail::tuple_like_1<T>(std::make_index_sequence<std::tuple_size<T>::value>());
};

// NOLINTEND(modernize-type-traits))


template<typename T, size_t... Is>
auto make_key_tuple(T const& tuple, std::index_sequence<Is...>)
{
	return std::tuple<std::tuple_element_t<Is, T> const&...>(get<Is>(tuple)...);
}


struct select_key_cpo
{
	template<typename T, typename Selector>
	friend T const& tag_invoke(select_key_cpo, T const& key, Selector const&)
	{
		return key;
	}

	template<typename T, typename Selector>
	[[nodiscard]] vsm_static_operator decltype(auto) operator()(
		T const& key,
		Selector const& selector) vsm_static_operator_const noexcept
	{
		return tag_invoke(select_key_cpo(), key, selector);
	}
};

struct normalize_key_cpo
{
	template<typename... Ts>
	friend std::tuple<Ts...> const& tag_invoke(normalize_key_cpo, std::tuple<Ts...> const& tuple)
	{
		return tuple;
	}

	template<tuple_like T>
	friend auto tag_invoke(normalize_key_cpo, T const& tuple)
	{
		return detail::make_key_tuple(tuple, std::make_index_sequence<std::tuple_size_v<T>>());
	}


	template<typename T, size_t Size>
	friend void tag_invoke(normalize_key_cpo, T const(&array)[Size]) = delete;

	/// @brief A character array is normalized as a null terminated string.
	template<character T, size_t Size>
	friend array_view<T> tag_invoke(normalize_key_cpo, T const(&array)[Size])
	{
		vsm_assert(
			array[Size - 1] == static_cast<T>(0) &&
			"Character array keys must be null terminated.");

		std::basic_string_view<T> const string(array);
		return array_view<T>(string.data(), string.size());
	}


	template<typename T, size_t Size>
	friend array_view<std::remove_cv_t<T>> tag_invoke(
		normalize_key_cpo,
		std::array<T, Size> const& array)
	{
		return array_view<std::remove_cv_t<T>>(array.data(), array.size());
	}

	template<not_same_as<bool> T, typename Allocator>
	friend array_view<T> tag_invoke(normalize_key_cpo, std::vector<T, Allocator> const& vector)
	{
		return array_view<T>(vector.data(), vector.size());
	}

	template<character T, typename Allocator>
	friend array_view<T> tag_invoke(
		normalize_key_cpo,
		std::basic_string<T, std::char_traits<T>, Allocator> const& string)
	{
		return array_view<T>(string.data(), string.size());
	}

	template<character T>
	friend array_view<T> tag_invoke(
		normalize_key_cpo,
		std::basic_string_view<T, std::char_traits<T>> const string)
	{
		return array_view<T>(string.data(), string.size());
	}


	template<typename T>
	friend T const& tag_invoke(normalize_key_cpo, T const& key)
	{
		return key;
	}

	template<typename T>
	[[nodiscard]] vsm_static_operator decltype(auto) operator()(T const& key) vsm_static_operator_const noexcept
		requires tag_invocable<normalize_key_cpo, T const&>
	{
		return tag_invoke(normalize_key_cpo(), key);
	}
};

} // namespace detail


inline constexpr detail::select_key_cpo select_key = {};
inline constexpr detail::normalize_key_cpo normalize_key = {};

template<typename K>
using normalize_key_t = decltype(normalize_key(std::declval<K const&>()));


template<typename K>
struct key_concept
{
	using type = K;
};

template<typename T>
struct key_concept<array_view<T>>
{
	using type = T[];
};

/// @brief The ideal form of the normalized key type @p K, used to decide whether keys of two types
///        are interchangeable.
template<typename K>
using key_concept_t = typename key_concept<std::remove_cvref_t<K>>::type;


template<typename T>
class key_ref
{
	T const& m_key;

public:
	explicit key_ref(T const& key) noexcept
		: m_key(key)
	{
	}

	explicit key_ref(T const&& key) noexcept = delete;

	[[nodiscard]] vsm_always_inline T const& get() const noexcept
	{
		return m_key;
	}
};

/// @brief Tag passed to a key selector together with a @ref key_ref to the table's own key type.
struct homogeneous_key_t
{
	explicit homogeneous_key_t() = default;
};

/// @brief Tag passed to a key selector together with a @ref key_ref to a lookup key of a type
///        other than the table's key type.
struct heterogeneous_key_t
{
	explicit heterogeneous_key_t() = default;
};


template<typename KeySelector, typename T>
concept key_selector = requires (KeySelector const& key_selector, T const& object)
{
	{ key_selector(object) } -> not_same_as<void>;
};

struct identity_key_selector
{
	template<typename T>
	[[nodiscard]] vsm_static_operator T const& operator()(
		T const& key) vsm_static_operator_const noexcept
	{
		return key;
	}
};

struct address_key_selector
{
	template<typename T>
	[[nodiscard]] vsm_static_operator T const* operator()(
		T const& key) vsm_static_operator_const noexcept
	{
		return &key;
	}
};

struct default_key_selector
{
	template<typename T>
	[[nodiscard]] vsm_static_operator decltype(auto) operator()(
		T const& key) vsm_static_operator_const noexcept
	{
		return tag_invoke(select_key, key, default_key_selector());
	}
};

} // namespace vsm

// NOLINTEND(bugprone-return-const-ref-from-parameter)
