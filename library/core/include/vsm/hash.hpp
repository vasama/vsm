#pragma once

#include <vsm/concepts.hpp>
#include <vsm/detail/standard_fwd.hpp>
#include <vsm/standard.hpp>
#include <vsm/tag_invoke.hpp>
#include <vsm/type_traits.hpp>

#include <array>
#include <bit>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>

#include <cstddef>

namespace vsm {
namespace detail {

template<typename T>
inline constexpr bool is_trivially_hashable_v = false;

template<std::integral T>
inline constexpr bool is_trivially_hashable_v<T> = true;

//TODO: Add conditional DLL export
extern void const* const aslr_seed;


template<auto Mix, std::unsigned_integral T>
T mix_unsigned_integer(T state, std::unsigned_integral auto value)
{
	if constexpr (sizeof(value) <= sizeof(state))
	{
		state = Mix(state, static_cast<T>(value));
	}
	else
	{
		static constexpr size_t size_ratio = sizeof(value) / sizeof(state);
		static constexpr size_t state_bits = sizeof(state) * CHAR_BIT;

		for (size_t i = 0; i < size_ratio; ++i)
		{
			state = Mix(state, static_cast<T>(value));
			value >>= state_bits;
		}
	}
	return state;
}


struct hash_append_cpo;

template<typename T, typename State>
concept _hash_appendable_to =
	tag_invocable<hash_append_cpo, State&, T const&> ||
	is_trivially_hashable_v<T> ||
	requires (T const& value) { std::hash<T>()(value); };

template<typename T, typename State>
concept hash_appendable_to = _hash_appendable_to<std::remove_cvref_t<T>, State>;


struct hash_append_bits_cpo
{
	template<typename State, typename T>
	friend void tag_invoke(hash_append_bits_cpo, State& state, T const& value)
		requires is_trivially_hashable_v<T>
	{
		tag_invoke(
			hash_append_bits_cpo(),
			state,
			reinterpret_cast<void const*>(&value),
			sizeof(T));
	}

	template<typename State, typename T>
	vsm_static_operator void operator()(State& state, T const& value) vsm_static_operator_const
		requires tag_invocable<hash_append_bits_cpo, State&, T const&>
	{
		tag_invoke(hash_append_bits_cpo(), state, value);
	}

	template<typename State>
	vsm_static_operator void operator()(
		State& state,
		void const* const data,
		size_t const size) vsm_static_operator_const
		requires tag_invocable<hash_append_bits_cpo, State&, void const*, size_t>
	{
		tag_invoke(hash_append_bits_cpo(), state, data, size);
	}
};
static constexpr hash_append_bits_cpo hash_append_bits = {};


template<typename State, typename... Ts, size_t... Is>
void hash_append_tuple(State& state, std::tuple<Ts...> const& tuple, std::index_sequence<Is...>);

template<typename State, typename T>
void hash_append_sequence(State& state, T const* data, size_t size);

template<
	typename State,
	typename Key,
	typename T,
	typename Compare,
	typename KeyContainer,
	typename MappedContainer>
void hash_append_standard(
	State& state,
	std::flat_map<Key, T, Compare, KeyContainer, MappedContainer> const& map);

template<
	typename State,
	typename Key,
	typename T,
	typename Compare,
	typename KeyContainer,
	typename MappedContainer>
void hash_append_standard(
	State& state,
	std::flat_multimap<Key, T, Compare, KeyContainer, MappedContainer> const& map);

template<typename State, typename Key, typename Compare, typename KeyContainer>
void hash_append_standard(
	State& state,
	std::flat_multiset<Key, Compare, KeyContainer> const& set);

template<typename State, typename Key, typename Compare, typename KeyContainer>
void hash_append_standard(State& state, std::flat_set<Key, Compare, KeyContainer> const& set);

template<typename State, typename T, size_t Capacity>
void hash_append_standard(State& state, std::inplace_vector<T, Capacity> const& vector);

template<typename State, typename Key, typename T, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::map<Key, T, Compare, Allocator> const& map);

template<typename State, typename Key, typename T, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::multimap<Key, T, Compare, Allocator> const& map);

template<typename State, typename Key, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::multiset<Key, Compare, Allocator> const& set);

template<typename State, typename T>
void hash_append_standard(State& state, std::optional<T> const& optional);

template<typename State, typename Key, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::set<Key, Compare, Allocator> const& set);

template<typename State, typename... Ts>
void hash_append_standard(State& state, std::variant<Ts...> const& variant);

template<typename State, typename T, typename Allocator>
void hash_append_standard(State& state, std::vector<T, Allocator> const& vector);

struct hash_append_cpo
{
	template<typename State>
	friend void tag_invoke(hash_append_cpo, State& state, std::same_as<bool> auto const value)
	{
		hash_append_bits(state, static_cast<unsigned char>(value));
	}

	template<typename State, std::integral T>
	friend void tag_invoke(hash_append_cpo, State& state, T const value)
	{
		// C++ requires two's complement, so we might as well convert the integer to its unsigned
		// counterpart which has the same bit representation. This reduces the number of template
		// instantiations.
		hash_append_bits(state, static_cast<std::make_unsigned_t<T>>(value));
	}

	template<typename State, std::floating_point T>
		requires not_same_as<T, long double>
	friend void tag_invoke(hash_append_cpo, State& state, T value)
	{
		if (value == static_cast<T>(0.0))
		{
			value = static_cast<T>(0.0);
		}

		hash_append_bits(state, static_cast<void const*>(&value), sizeof(T));
	}

	template<typename State, typename T, size_t Size>
	friend void tag_invoke(hash_append_cpo, State& state, T const(& array)[Size]) = delete;

	template<typename State, object_pointer Pointer>
	friend void tag_invoke(hash_append_cpo, State& state, Pointer const ptr)
	{
		auto const value = reinterpret_cast<uintptr_t>(ptr);
		uintptr_t const data[2] = { value, value };
		hash_append_bits(state, static_cast<void const*>(data), sizeof(data));
	}

	template<typename State, hash_appendable_to<State> T, size_t Size>
	friend void tag_invoke(hash_append_cpo, State& state, std::array<T, Size> const& array)
	{
		detail::hash_append_sequence(state, array.data(), Size);
	}

	template<typename State, hash_appendable_to<State> T, typename Allocator>
		requires not_same_as<T, bool>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::vector<T, Allocator> const& vector)
	{
		detail::hash_append_standard(state, vector);
	}

	template<typename State, hash_appendable_to<State> T, size_t Capacity>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::inplace_vector<T, Capacity> const& vector)
	{
		detail::hash_append_standard(state, vector);
	}

	template<typename State, hash_appendable_to<State> Key, typename Compare, typename Allocator>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::set<Key, Compare, Allocator> const& set)
	{
		detail::hash_append_standard(state, set);
	}

	template<typename State, hash_appendable_to<State> Key, typename Compare, typename Allocator>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::multiset<Key, Compare, Allocator> const& set)
	{
		detail::hash_append_standard(state, set);
	}

	template<
		typename State,
		hash_appendable_to<State> Key,
		hash_appendable_to<State> T,
		typename Compare,
		typename Allocator>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::map<Key, T, Compare, Allocator> const& map)
	{
		detail::hash_append_standard(state, map);
	}

	template<
		typename State,
		hash_appendable_to<State> Key,
		hash_appendable_to<State> T,
		typename Compare,
		typename Allocator>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::multimap<Key, T, Compare, Allocator> const& map)
	{
		detail::hash_append_standard(state, map);
	}

	template<typename State, hash_appendable_to<State> Key, typename Compare, typename KeyContainer>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::flat_set<Key, Compare, KeyContainer> const& set)
	{
		detail::hash_append_standard(state, set);
	}

	template<typename State, hash_appendable_to<State> Key, typename Compare, typename KeyContainer>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::flat_multiset<Key, Compare, KeyContainer> const& set)
	{
		detail::hash_append_standard(state, set);
	}

	template<
		typename State,
		hash_appendable_to<State> Key,
		hash_appendable_to<State> T,
		typename Compare,
		typename KeyContainer,
		typename MappedContainer>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::flat_map<Key, T, Compare, KeyContainer, MappedContainer> const& map)
	{
		detail::hash_append_standard(state, map);
	}

	template<
		typename State,
		hash_appendable_to<State> Key,
		hash_appendable_to<State> T,
		typename Compare,
		typename KeyContainer,
		typename MappedContainer>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::flat_multimap<Key, T, Compare, KeyContainer, MappedContainer> const& map)
	{
		detail::hash_append_standard(state, map);
	}

	template<typename State, hash_appendable_to<State> T, typename Allocator>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::basic_string<T, std::char_traits<T>, Allocator> const& string)
	{
		detail::hash_append_sequence(state, string.data(), string.size());
	}

	template<typename State, hash_appendable_to<State> T>
	friend void tag_invoke(
		hash_append_cpo,
		State& state,
		std::basic_string_view<T, std::char_traits<T>> const string)
	{
		detail::hash_append_sequence(state, string.data(), string.size());
	}

	template<typename State, hash_appendable_to<State> T>
	friend void tag_invoke(hash_append_cpo, State& state, std::optional<T> const& optional)
	{
		detail::hash_append_standard(state, optional);
	}

	template<typename State, hash_appendable_to<State>... Ts>
	friend void tag_invoke(hash_append_cpo, State& state, std::variant<Ts...> const& variant)
	{
		detail::hash_append_standard(state, variant);
	}

	template<typename State, hash_appendable_to<State> First, hash_appendable_to<State> Second>
	friend void tag_invoke(hash_append_cpo, State& state, std::pair<First, Second> const& pair)
	{
		hash_append_cpo()(state, pair.first);
		hash_append_cpo()(state, pair.second);
	}

	template<typename State, hash_appendable_to<State>... Ts>
	friend void tag_invoke(hash_append_cpo, State& state, std::tuple<Ts...> const& tuple)
	{
		detail::hash_append_tuple(state, tuple, std::index_sequence_for<Ts...>());
	}

	template<typename State, non_cvref T>
		requires hash_appendable_to<T, State>
	vsm_static_operator void operator()(State& state, T const& value) vsm_static_operator_const
	{
		if constexpr (tag_invocable<hash_append_cpo, State&, T const&>)
		{
			tag_invoke(hash_append_cpo(), state, value);
		}
		else if constexpr (is_trivially_hashable_v<T>)
		{
			tag_invoke(hash_append_bits_cpo(), state, value);
		}
		else
		{
			tag_invoke(hash_append_bits_cpo(), state, std::hash<T>()(value));
		}
	}

	template<typename State, std::input_iterator Iterator, std::sentinel_for<Iterator> Sentinel>
		requires hash_appendable_to<std::iter_value_t<Iterator>, State>
	vsm_static_operator void operator()(
		State& state,
		Iterator begin,
		Sentinel end) vsm_static_operator_const
	{
		using value_type = std::remove_cv_t<std::iter_value_t<Iterator>>;

		if constexpr (tag_invocable<hash_append_cpo, State, Iterator, Sentinel>)
		{
			tag_invoke(hash_append_cpo(), state, vsm_move(begin), vsm_move(end));
		}
		else if constexpr (
			is_trivially_hashable_v<value_type> &&
			std::contiguous_iterator<Iterator> &&
			std::sized_sentinel_for<Sentinel, Iterator>)
		{
			std::same_as<value_type> auto const* const data = std::to_address(begin);

			hash_append_bits(
				state,
				reinterpret_cast<void const*>(data),
				static_cast<size_t>(end - begin) * sizeof(value_type));
		}
		else
		{
			for (; begin != end; ++begin)
			{
				operator()(state, *begin);
			}
		}
	}
};
static constexpr hash_append_cpo hash_append = {};

template<typename State, typename... Ts, size_t... Is>
void hash_append_tuple(State& state, std::tuple<Ts...> const& tuple, std::index_sequence<Is...>)
{
	(detail::hash_append(state, std::get<Is>(tuple)), ...);
}

template<typename State, typename T>
void hash_append_sequence(State& state, T const* const data, size_t const size)
{
	detail::hash_append(state, data, data + size);
	detail::hash_append(state, size);
}

} // namespace detail

using detail::is_trivially_hashable_v;

[[nodiscard]] inline size_t get_aslr_seed()
{
	return static_cast<size_t>(reinterpret_cast<uintptr_t>(&detail::aslr_seed));
}


using detail::hash_append_bits;
using detail::hash_appendable_to;
using detail::hash_append;

using detail::hash_append_tuple;
using detail::hash_append_sequence;


struct default_hash_policy {};

template<typename Hash, typename Policy>
struct basic_hasher_state : Hash::state_type {};

template<typename Hash, typename Policy = default_hash_policy>
struct basic_hasher
{
	template<hash_appendable_to<basic_hasher_state<Hash, Policy>> T>
	vsm_static_operator constexpr size_t operator()(T const& value) vsm_static_operator_const
	{
		basic_hasher_state<Hash, Policy> state = { Hash::initialize(get_aslr_seed()) };
		vsm::hash_append(state, value);
		return Hash::finalize(static_cast<typename Hash::state_type const&>(state));
	}
};

} // namespace vsm
