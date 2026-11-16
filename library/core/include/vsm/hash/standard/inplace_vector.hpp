#pragma once

#include <vsm/hash.hpp>

#if __cpp_lib_inplace_vector
#	include <inplace_vector>

namespace vsm::detail {

template<typename State, typename T, size_t Capacity>
void hash_append_standard(State& state, std::inplace_vector<T, Capacity> const& vector)
{
	detail::hash_append_sequence(state, vector.data(), vector.size());
}

} // namespace vsm::detail
#endif
