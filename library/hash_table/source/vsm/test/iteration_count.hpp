#pragma once

#include <cstddef>

namespace vsm::test {

/// @brief Counts the elements of a table by iterating over it.
/// @note Unlike this, @c std::ranges::distance returns @c size() for a sized range, without
///       iterating.
size_t iteration_count(auto const& table)
{
	size_t count = 0;
	for (auto it = table.begin(); it != table.end(); ++it)
	{
		++count;
	}
	return count;
}

} // namespace vsm::test
