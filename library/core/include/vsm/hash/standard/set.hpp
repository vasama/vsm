#pragma once

#include <vsm/hash.hpp>

#include <set>

namespace vsm::detail {

template<typename State, typename Key, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::set<Key, Compare, Allocator> const& set)
{
	detail::hash_append(state, set.begin(), set.end());
	detail::hash_append(state, set.size());
}

template<typename State, typename Key, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::multiset<Key, Compare, Allocator> const& set)
{
	detail::hash_append(state, set.begin(), set.end());
	detail::hash_append(state, set.size());
}

} // namespace vsm::detail
