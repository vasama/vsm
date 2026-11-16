#pragma once

#include <vsm/hash.hpp>

#include <optional>

namespace vsm::detail {

template<typename State, typename T>
void hash_append_standard(State& state, std::optional<T> const& optional)
{
	if (optional.has_value())
	{
		detail::hash_append(state, *optional);
	}

	detail::hash_append(state, optional.has_value());
}

} // namespace vsm::detail
