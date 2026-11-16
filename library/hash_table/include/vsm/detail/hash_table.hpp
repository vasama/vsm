#pragma once

#include <vsm/concepts.hpp>
#include <vsm/key_selector.hpp>
#include <vsm/standard.hpp>
#include <vsm/utility.hpp>

#include <cstddef>
#include <utility>

namespace vsm {

template<typename KeySelector, typename Hasher, typename Comparator>
struct hash_table_policies
{
	using key_selector_type = KeySelector;
	using hasher_type = Hasher;
	using comparator_type = Comparator;

	vsm_no_unique_address KeySelector key_selector;
	vsm_no_unique_address Hasher hasher;
	vsm_no_unique_address Comparator comparator;
};

namespace detail {

template<typename K, typename KeySelector, typename Key>
inline vsm_always_inline decltype(auto)
select_table_key(KeySelector const& key_selector, Key const& key)
{
	using tag_type = select_t<std::is_same_v<Key, K>, homogeneous_key_t, heterogeneous_key_t>;

	if constexpr (requires { key_selector(tag_type(), key_ref<Key>(key)); })
	{
		return key_selector(tag_type(), key_ref<Key>(key));
	}
	else if constexpr (std::is_same_v<Key, K>)
	{
		if constexpr (requires { key_selector(key); })
		{
			return key_selector(key);
		}
		else
		{
			return key;
		}
	}
	else
	{
		return key;
	}
}

template<typename P, typename K>
using select_table_key_t = decltype(detail::select_table_key<K>(
	std::declval<typename P::key_selector_type const&>(),
	std::declval<K const&>()));

template<typename Key, typename K, typename P>
concept hash_table_key_4 =
	std::same_as<key_concept_t<Key>, key_concept_t<K>> &&
	requires (P const& policies)
	{
		// The lookup key must be hashable. The table key is checked elsewhere.
		policies.hasher(std::declval<Key const&>());

		// The lookup key must be comparable against the table key, both ways.
		policies.comparator(std::declval<Key const&>(), std::declval<K const&>());
		policies.comparator(std::declval<K const&>(), std::declval<Key const&>());
	};

template<typename Key, typename K, typename P>
concept hash_table_key_3 = hash_table_key_4<normalize_key_t<Key>, normalize_key_t<K>, P>;

template<typename Key, typename K, typename P>
concept hash_table_key_2 = hash_table_key_3<Key, select_table_key_t<P, K>, P>;

template<typename Key, typename K, typename P>
concept hash_table_key_1 = requires (Key const& key, P const& p)
{
	{ select_table_key<K>(p.key_selector, key) } -> hash_table_key_2<K, P>;
};

template<typename Key, typename Table>
concept hash_table_key = hash_table_key_1<
	Key,
	typename Table::key_type,
	typename Table::policies_type>;


template<typename Base, typename P>
struct hash_table_policies_layout : Base
{
	vsm_no_unique_address P policies;

	hash_table_policies_layout() = default;

	explicit hash_table_policies_layout(any_cvref_of<P> auto&& policies)
		: policies(vsm_forward(policies))
	{
	}
};

template<typename Base, typename A>
struct hash_table_allocator_layout : Base
{
	vsm_no_unique_address A allocator;

	hash_table_allocator_layout() = default;

	explicit hash_table_allocator_layout(any_cvref_of<A> auto&& allocator, auto&&... args)
		: allocator(vsm_forward(allocator))
		, Base(vsm_forward(args)...)
	{
	}
};

template<typename Base, typename T, size_t C, size_t ExtraSize = 0>
struct hash_table_storage_layout : Base
{
	using Base::Base;

	std::byte mutable storage alignas(T)[C * sizeof(T) + ExtraSize];
};

template<typename Base, typename T, size_t ExtraSize>
struct hash_table_storage_layout<Base, T, 0, ExtraSize> : Base
{
	using Base::Base;
};


template<typename T, typename Table>
concept hash_table_iterator = any_of<
	T,
	typename Table::iterator,
	typename Table::single_iterator,
	typename Table::const_iterator,
	typename Table::const_single_iterator>;

} // namespace detail
} // namespace vsm
