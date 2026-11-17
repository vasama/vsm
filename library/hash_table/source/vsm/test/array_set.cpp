#include <vsm/array_set.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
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
	CHECK(!set.contains(size_t(0)));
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

TEST_CASE(
	"array_set elements with colliding hashes can be erased by iterator",
	"[hash_table][array_table][array_set]")
{
	// With the identity hasher, multiples of a power of two larger than the bucket count all have
	// the same ideal bucket, so erasing by iterator has to probe past the buckets of other
	// elements to find the one referring to the erased element.

	using set_type = array_set<
		size_t,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity>;

	size_t const count = 32;
	auto const key = [](size_t const i) { return i << 16; };

	for (size_t erased = 0; erased < count; ++erased)
	{
		CAPTURE(erased);

		set_type set;
		for (size_t i = 0; i < count; ++i)
		{
			REQUIRE(set.insert(key(i)).inserted);
		}

		auto const iterator = set.find(key(erased));
		REQUIRE(iterator != set.end());
		set.erase(iterator);

		REQUIRE(set.size() == count - 1);
		REQUIRE(std::ranges::equal(
			set,
			std::views::iota(size_t(0), count)
				| std::views::filter([&](size_t const i) { return i != erased; })
				| std::views::transform(key)));

		for (size_t i = 0; i < count; ++i)
		{
			CAPTURE(i);
			REQUIRE(set.contains(key(i)) == (i != erased));
		}
	}
}

TEST_CASE(
	"array_set keys of other types are converted to the key type",
	"[hash_table][array_table][array_set]")
{
	array_set<size_t> set;

	REQUIRE(set.insert(1u).inserted);
	REQUIRE(!set.insert(size_t(1)).inserted);
	REQUIRE(!set.insert_or_assign(static_cast<uint8_t>(1)).inserted);
	REQUIRE(set.size() == 1);

	REQUIRE(set.find_ptr(1u) != nullptr);
	REQUIRE(set.count(1u) == 1);
	REQUIRE(set.contains(static_cast<uint8_t>(1)));
	REQUIRE(!set.contains(2u));

	REQUIRE(set.find(1u) != set.end());
	REQUIRE(set.erase(2u) == 0);
	REQUIRE(set.erase(1u) == 1);
	REQUIRE(set.find(1u) == set.end());
}

} // namespace
