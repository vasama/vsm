#include <vsm/swiss_map.hpp>

#include <catch2/catch_all.hpp>

#include <stdexcept>
#include <string_view>
#include <unordered_map>

using namespace vsm;

namespace {

void check_element(auto const& map, size_t const k, size_t const v)
{
	auto const e = map.find_ptr(k);
	REQUIRE(e != nullptr);
	CHECK(e->key == k);
	CHECK(e->value == v);
}

template<typename Allocator, size_t Capacity>
struct map_template
{
	template<typename K, typename V>
	using type = small_swiss_map<K, V, Capacity>;
};

using map_types = std::tuple<
	map_template<default_allocator, 0>,
	map_template<default_allocator, 15>
>;

using std_map_type = std::unordered_map<size_t, size_t>;

TEMPLATE_LIST_TEST_CASE("swiss_map default constructor", "[hash_table][swiss_table][swiss_map]", map_types)
{
	using key_type = size_t;
	using map_type = typename TestType::template type<key_type, key_type>;

	map_type const map;
	CHECK(map.empty());
	CHECK(map.size() == 0);
}

TEST_CASE("swiss_map string_view", "[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::string_view, size_t> m;
	CHECK(m.insert("blah", 42u).inserted);
	CHECK(m.at("blah") == 42u);
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map insert does not replace an existing element",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;

	auto const r1 = map.insert(size_t(1), 10u);
	REQUIRE(r1.inserted);

	auto const r2 = map.insert(size_t(1), 20u);
	REQUIRE(!r2.inserted);
	REQUIRE(r2.iterator == r1.iterator);

	REQUIRE(map.size() == 1);
	check_element(map, 1, 10);
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map erase of an absent key does nothing",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;
	REQUIRE(map.erase(size_t(1)) == 0);

	REQUIRE(map.insert(size_t(1), 10u).inserted);
	REQUIRE(map.erase(size_t(2)) == 0);
	REQUIRE(map.size() == 1);
	check_element(map, 1, 10);

	REQUIRE(map.erase(size_t(1)) == 1);
	REQUIRE(map.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map at throws for an absent key",
	"[hash_table][swiss_table][swiss_map]",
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
	"swiss_map reserve allocates capacity up front",
	"[hash_table][swiss_table][swiss_map]",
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
		check_element(map, i, i);
	}
}

TEMPLATE_LIST_TEST_CASE("swiss_map insert & find", "[hash_table][swiss_table][swiss_map]", map_types)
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
}

} // namespace
