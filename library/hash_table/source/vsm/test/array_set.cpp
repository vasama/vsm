#include <vsm/array_set.hpp>

#include <vsm/test/iteration_count.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <new>
#include <ranges>
#include <stdexcept>
#include <string>
#include <tuple>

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

namespace {

struct throwing_element
{
	size_t key;

	// Long enough not to fit in the small string buffer, so that ASan detects destroying it twice.
	std::string string;

	bool throw_on_copy;

	explicit throwing_element(size_t const key, bool const throw_on_copy)
		: key(key)
		, string(40, 'x')
		, throw_on_copy(throw_on_copy)
	{
	}

	throwing_element(throwing_element const& other)
		: key(other.key)
		, string(other.string)
		, throw_on_copy(other.throw_on_copy)
	{
		if (throw_on_copy)
		{
			throw std::runtime_error("throwing_element");
		}
	}

	throwing_element(throwing_element&&) noexcept = default;
	throwing_element& operator=(throwing_element&&) noexcept = default;
};

struct throwing_element_by_key
{
	size_t const& operator()(throwing_element const& element) const
	{
		return element.key;
	}
};

using throwing_set_types = std::tuple<
	small_array_set<throwing_element, 0, throwing_element_by_key>,
	small_array_set<throwing_element, 15, throwing_element_by_key>
>;

} // namespace

TEMPLATE_LIST_TEST_CASE(
	"array_set is unchanged when constructing an element throws",
	"[hash_table][array_table][array_set]",
	throwing_set_types)
{
	using set_type = TestType;

	size_t const count = 100;

	// Inserting an lvalue copies it into the new slot. Throw before every successful insert, so
	// that some throws happen right after growing.
	set_type set;
	for (size_t i = 0; i < count; ++i)
	{
		throwing_element const throwing(count + i, /* throw_on_copy: */ true);
		CHECK_THROWS_AS(set.insert(throwing), std::runtime_error);
		REQUIRE(set.size() == i);
		REQUIRE(!set.contains(count + i));

		throwing_element const element(i, /* throw_on_copy: */ false);
		REQUIRE(set.insert(element).inserted);
	}

	REQUIRE(set.size() == count);
	REQUIRE(test::iteration_count(set) == count);

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(set.contains(i));
		REQUIRE(!set.contains(count + i));
	}
}

namespace {

// Fails every allocation, recording the requested size.
struct recording_failing_allocator
{
	static inline size_t s_requested_size = 0;

	[[nodiscard]] allocation allocate(
		size_t const min_size,
		[[maybe_unused]] size_t const max_size) const noexcept
	{
		s_requested_size = min_size;
		return allocation(nullptr);
	}

	void deallocate([[maybe_unused]] allocation const allocation) const noexcept
	{
	}
};

template<typename Set>
void check_max_size_storage()
{
	Set set;

	recording_failing_allocator::s_requested_size = 0;
	CHECK_THROWS_AS(set.reserve(set.max_size()), std::bad_alloc);

	// The storage size does not overflow: it holds at least max_size() elements.
	CHECK(recording_failing_allocator::s_requested_size / sizeof(typename Set::value_type) >= set.max_size());
}

} // namespace

TEST_CASE(
	"array_set reserving max_size requests storage for max_size elements",
	"[hash_table][array_table][array_set]")
{
	SECTION("1 byte elements")
	{
		check_max_size_storage<array_set<char, default_key_selector, recording_failing_allocator>>();
	}

	SECTION("1024 byte elements")
	{
		check_max_size_storage<array_set<std::array<char, 1024>, default_key_selector, recording_failing_allocator>>();
	}
}
