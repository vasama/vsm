#pragma once

#include <vsm/hash.hpp>

#include <variant>

namespace vsm::detail {

template<typename State, typename... Ts>
void hash_append_standard(State& state, std::variant<Ts...> const& variant)
{
	if (!variant.valueless_by_exception())
	{
		std::visit([&](auto const& value) { detail::hash_append(state, value); }, variant);
	}

	detail::hash_append(state, variant.index());
}

} // namespace vsm::detail
