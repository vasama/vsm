#pragma once

#include <vsm/hash.hpp>

#if __cpp_lib_flat_map
#	include <flat_map>

namespace vsm::detail {

template<
	typename State,
	typename Key,
	typename T,
	typename Compare,
	typename KeyContainer,
	typename MappedContainer>
void hash_append_standard(
	State& state,
	std::flat_map<Key, T, Compare, KeyContainer, MappedContainer> const& map)
{
	detail::hash_append(state, map.begin(), map.end());
	detail::hash_append(state, map.size());
}

template<
	typename State,
	typename Key,
	typename T,
	typename Compare,
	typename KeyContainer,
	typename MappedContainer>
void hash_append_standard(
	State& state,
	std::flat_multimap<Key, T, Compare, KeyContainer, MappedContainer> const& map)
{
	detail::hash_append(state, map.begin(), map.end());
	detail::hash_append(state, map.size());
}

} // namespace vsm::detail
#endif
