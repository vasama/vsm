#include <vsm/algorithm/remove_unstable.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <string_view>
#include <vector>

using namespace vsm;

namespace {

TEST_CASE("remove_unstable", "[algorithm]")
{
	static constexpr std::string_view string = "abcdefghijklmnopqrstuvxyz";
	static constexpr std::string_view remove = "a   ef     l n    s  v  z";
	static constexpr std::string_view expect = "ybcdxughijktmropq";

	std::string buffer = std::string(string);

	buffer.erase(
		remove_if_unstable(
			buffer.begin(),
			buffer.end(),
			[](char const x) { return remove.contains(x); }),
		buffer.end());

	CHECK(buffer == expect);
}

// For every subset of positions of a vector of 6 elements, removes the elements at those
// positions and checks that exactly the other elements remain, in some order.
TEST_CASE("remove_unstable and remove_if_unstable remove exactly the matching elements", "[algorithm]")
{
	static constexpr size_t size = 6;
	bool const by_value = GENERATE(false, true);
	CAPTURE(by_value);

	for (size_t size_i = 0; size_i <= size; ++size_i)
	{
		for (unsigned mask = 0; mask < (1u << size_i); ++mask)
		{
			CAPTURE(size_i, mask);

			// Matching elements are 0, the others are their position plus one.
			std::vector<int> values;
			for (size_t i = 0; i < size_i; ++i)
			{
				values.push_back((mask >> i & 1) != 0 ? 0 : static_cast<int>(i) + 1);
			}

			std::vector<int> expected = values;
			expected.erase(std::remove(expected.begin(), expected.end(), 0), expected.end());

			auto const new_end = by_value
				? remove_unstable(values.begin(), values.end(), 0)
				: remove_if_unstable(values.begin(), values.end(), [](int const x) { return x == 0; });

			values.erase(new_end, values.end());
			std::ranges::sort(values);

			REQUIRE(values == expected);
		}
	}
}

} // namespace
