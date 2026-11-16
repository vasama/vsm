#pragma once

#include <vsm/hash.hpp>

#if __cpp_lib_flat_set
#	include <flat_set>

namespace vsm::detail {

template<typename State, typename Key, typename Compare, typename KeyContainer>
void hash_append_standard(State& state, std::flat_set<Key, Compare, KeyContainer> const& set)
{
	detail::hash_append(state, set.begin(), set.end());
	detail::hash_append(state, set.size());
}

template<typename State, typename Key, typename Compare, typename KeyContainer>
void hash_append_standard(
	State& state,
	std::flat_multiset<Key, Compare, KeyContainer> const& set)
{
	detail::hash_append(state, set.begin(), set.end());
	detail::hash_append(state, set.size());
}

} // namespace vsm::detail
#endif
