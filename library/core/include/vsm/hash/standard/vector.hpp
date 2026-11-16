#pragma once

#include <vsm/hash.hpp>

#include <vector>

namespace vsm::detail {

template<typename State, typename T, typename Allocator>
void hash_append_standard(State& state, std::vector<T, Allocator> const& vector)
{
	detail::hash_append_sequence(state, vector.data(), vector.size());
}

} // namespace vsm::detail
