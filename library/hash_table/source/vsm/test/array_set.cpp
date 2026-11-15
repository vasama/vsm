#include <vsm/array_set.hpp>

#include <catch2/catch_all.hpp>

#include <ranges>

using namespace vsm;

namespace {

template<size_t Capacity>
struct set_template
{
	template<typename T>
	using type = small_array_set<T, Capacity>;
};

using set_types = std::tuple<
	set_template<0>,
	set_template<15>
>;

TEMPLATE_LIST_TEST_CASE(
	"array_set can be default constructed",
	"[hash_table][array_table][array_set]",
	set_types)
{
	using set_type = typename TestType::template type<size_t>;

	set_type const set;
	CHECK(set.empty());
	CHECK(set.size() == 0);
	CHECK(!set.contains(0u));
}

TEMPLATE_LIST_TEST_CASE(
	"elements can be inserted into and erased from an array_set",
	"[hash_table][array_table][array_set]",
	set_types)
{
	using set_type = typename TestType::template type<size_t>;

	size_t const count = GENERATE(as<size_t>(), 1, 10, 100);

	set_type set;

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(set.insert(i).inserted);
		REQUIRE(!set.insert(i).inserted);
		REQUIRE(set.size() == i + 1);
	}

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(set.contains(i));
	}
	REQUIRE(!set.contains(count));

	// Array tables preserve insertion order.
	REQUIRE(std::ranges::equal(set, std::views::iota(static_cast<size_t>(0), count)));

	REQUIRE(set.erase(count) == 0);

	for (size_t i = 0; i < count; i += 2)
	{
		REQUIRE(set.erase(i) == 1);
	}

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(set.contains(i) == (i % 2 != 0));
	}
	REQUIRE(set.size() == count / 2);
}

} // namespace
