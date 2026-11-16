#pragma once

#include <vsm/hash.hpp>

#include <map>

namespace vsm::detail {

template<typename State, typename Key, typename T, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::map<Key, T, Compare, Allocator> const& map)
{
	detail::hash_append(state, map.begin(), map.end());
	detail::hash_append(state, map.size());
}

template<typename State, typename Key, typename T, typename Compare, typename Allocator>
void hash_append_standard(State& state, std::multimap<Key, T, Compare, Allocator> const& map)
{
	detail::hash_append(state, map.begin(), map.end());
	detail::hash_append(state, map.size());
}

} // namespace vsm::detail
