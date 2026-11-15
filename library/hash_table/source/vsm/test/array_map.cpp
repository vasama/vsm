#include <vsm/array_map.hpp>
#include <vsm/testing/allocator.hpp>

#include <catch2/catch_all.hpp>

#include <ranges>
#include <stdexcept>
#include <unordered_map>

using namespace vsm;

namespace {

template<typename Allocator, size_t Capacity>
struct map_template
{
	template<typename K, typename V>
	using type = small_array_map<K, V, Capacity, default_key_selector, Allocator>;
};

using map_types = std::tuple<
	map_template<default_allocator, 0>,
	map_template<default_allocator, 15>
>;

using std_map_type = std::unordered_map<size_t, size_t>;

TEMPLATE_LIST_TEST_CASE(
	"array_map can be default constructed",
	"[hash_table][array_table][array_map]",
	map_types)
{
	using key_type = size_t;
	using map_type = typename TestType::template type<key_type, key_type>;

	map_type const map;
	CHECK(map.empty());
	CHECK(map.size() == 0);
}

TEMPLATE_LIST_TEST_CASE(
	"elements can be inserted into a array_map",
	"[hash_table][array_table][array_map]",
	map_types)
{
	using key_type = size_t;
	using map_type = typename TestType::template type<key_type, key_type>;

	map_type map;

	for (size_t i = 0; i < 100; ++i)
	{
		auto const [iterator_1, inserted_1] = map.try_emplace(i, 1000 + i);
		auto const [iterator_2, inserted_2] = map.try_emplace(i, 2000 + i);

		REQUIRE(inserted_1);
		REQUIRE(iterator_1 != map.end());

		REQUIRE(!inserted_2);
		REQUIRE(iterator_2 == iterator_1);
		REQUIRE(iterator_2 != map.end());

		REQUIRE(iterator_1->key == i);
		REQUIRE(iterator_2->value == 1000 + i);
		REQUIRE(map.size() == i + 1);
	}

	for (size_t i = 0; i < 100; ++i)
	{
		auto const iterator = map.find(i);

		REQUIRE(iterator != map.end());
		REQUIRE(iterator->key == i);
		REQUIRE(iterator->value == 1000 + i);
	}

	for (auto const [i, p] : std::views::enumerate(map))
	{
		REQUIRE(p.key == static_cast<size_t>(i));
		REQUIRE(p.value == 1000 + static_cast<size_t>(i));
	}
}

TEMPLATE_LIST_TEST_CASE(
	"array_map at throws for an absent key",
	"[hash_table][array_table][array_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;
	REQUIRE(map.insert(size_t(1), 10u).inserted);

	CHECK(map.at(size_t(1)) == 10u);
	CHECK_THROWS_AS(map.at(size_t(2)), std::out_of_range);

	map_type const& const_map = map;
	CHECK(const_map.at(size_t(1)) == 10u);
	CHECK_THROWS_AS(const_map.at(size_t(2)), std::out_of_range);
}

TEMPLATE_LIST_TEST_CASE(
	"array_map reserve allocates capacity up front",
	"[hash_table][array_table][array_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	size_t const count = GENERATE(as<size_t>(), 1, 20, 100, 1000);

	map_type map;
	map.reserve(count);

	size_t const capacity = map.capacity();
	REQUIRE(capacity >= count);

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(map.insert(i, i).inserted);
	}
	REQUIRE(map.capacity() == capacity);

	for (size_t i = 0; i < count; ++i)
	{
		auto const* const element = map.find_ptr(i);
		REQUIRE(element != nullptr);
		REQUIRE(element->value == i);
	}
}

TEMPLATE_LIST_TEST_CASE(
	"array_map insert & find",
	"[hash_table][array_table][array_map]",
	map_types)
{
	using key_type = uint8_t;
	using map_type = typename TestType::template type<key_type, size_t>;

	size_t const count = GENERATE(as<size_t>(), 0, 10, 16, 20, 32);

	map_type vsm_map;
	std_map_type std_map;

	auto& rng = Catch::sharedRng();
	for (size_t i = 0; i < count; ++i)
	{
	retry_with_new_key:
		key_type const k = static_cast<key_type>(rng());

		if (!std_map.try_emplace(k, i).second)
		{
			goto retry_with_new_key;
		}

		CHECK(vsm_map.insert(k, i).inserted);
	}
	REQUIRE(vsm_map.size() == count);

	for (size_t i = 0, max = std::numeric_limits<key_type>::max(); i <= max; ++i)
	{
		key_type const k = static_cast<key_type>(i);

		auto std_iterator = std_map.find(k);
		bool const key_exists = std_iterator != std_map.end();
		auto const* const vsm_element = vsm_map.find_ptr(k);

		REQUIRE((vsm_element != nullptr) == key_exists);

		if (key_exists)
		{
			CHECK(vsm_element->key == k);
			CHECK(vsm_element->value == std_iterator->second);
		}
	}

	REQUIRE(std::ranges::equal(
		std::views::iota(static_cast<size_t>(0), count),
		vsm_map | std::views::transform([](auto const& x) { return x.value; })));
}

} // namespace
