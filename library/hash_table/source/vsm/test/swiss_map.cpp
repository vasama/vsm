#include <vsm/swiss_map.hpp>

#include <vsm/test/iteration_count.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <limits>
#include <new>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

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

template<typename Map>
consteval bool check_iterator_concepts()
{
	using sentinel = decltype(std::declval<Map&>().end());

	static_assert(std::forward_iterator<typename Map::iterator>);
	static_assert(std::forward_iterator<typename Map::const_iterator>);
	static_assert(std::forward_iterator<typename Map::single_iterator>);
	static_assert(std::forward_iterator<typename Map::const_single_iterator>);

	static_assert(std::sentinel_for<sentinel, typename Map::iterator>);
	static_assert(std::sentinel_for<sentinel, typename Map::const_iterator>);
	static_assert(std::sentinel_for<sentinel, typename Map::single_iterator>);
	static_assert(std::sentinel_for<sentinel, typename Map::const_single_iterator>);

	static_assert(std::ranges::forward_range<Map>);
	static_assert(std::ranges::forward_range<Map const>);

	return true;
}

static_assert(check_iterator_concepts<swiss_map<size_t, size_t>>());
static_assert(check_iterator_concepts<small_swiss_map<size_t, size_t, 15>>());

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

	auto const r1 = map.insert(static_cast<size_t>(1), 10u);
	REQUIRE(r1.inserted);

	auto const r2 = map.insert(static_cast<size_t>(1), 20u);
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
	REQUIRE(map.erase(static_cast<size_t>(1)) == 0);

	REQUIRE(map.insert(static_cast<size_t>(1), 10u).inserted);
	REQUIRE(map.erase(static_cast<size_t>(2)) == 0);
	REQUIRE(map.size() == 1);
	check_element(map, 1, 10);

	REQUIRE(map.erase(static_cast<size_t>(1)) == 1);
	REQUIRE(map.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map elements can be erased by iterator",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<std::string, size_t>;

	// Long enough not to fit in the small string buffer.
	auto const key = [](size_t const i)
	{
		return std::string(40, 'x') + std::to_string(i);
	};

	size_t const count = 100;

	map_type map;
	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(map.insert(key(i), i).inserted);
	}

	// Erase the even keys, alternating between mutable and const iterators.
	for (size_t i = 0; i < count; i += 2)
	{
		if (i % 4 == 0)
		{
			map.erase(map.find(key(i)));
		}
		else
		{
			map.erase(std::as_const(map).find(key(i)));
		}
	}
	REQUIRE(map.size() == count / 2);

	for (size_t i = 0; i < count; ++i)
	{
		auto const* const element = map.find_ptr(key(i));
		if (i % 2 == 0)
		{
			REQUIRE(element == nullptr);
		}
		else
		{
			REQUIRE(element != nullptr);
			REQUIRE(element->value == i);
		}
	}
	REQUIRE(test::iteration_count(map) == count / 2);

	// The erased slots can be reused.
	for (size_t i = 0; i < count; i += 2)
	{
		REQUIRE(map.insert(key(i), i).inserted);
	}
	REQUIRE(map.size() == count);

	while (!map.empty())
	{
		map.erase(map.begin());
	}
	REQUIRE(test::iteration_count(map) == 0);
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map iteration visits each element once",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	// Insert keys [0, count) and keep every stride-th one (none for stride 0). The sparse table has
	// whole groups without elements, the emptied one has only tombs and empty slots.
	auto const [count, stride] = GENERATE(table<size_t, size_t>({
		{ 0, 1 },
		{ 3, 1 },
		{ 100, 1 },
		{ 100, 2 },
		{ 1000, 97 },
		{ 100, 0 },
	}));
	CAPTURE(count, stride);

	map_type map;
	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(map.insert(i, i).inserted);
	}

	std::vector<size_t> expected;
	for (size_t i = 0; i < count; ++i)
	{
		if (stride != 0 && i % stride == 0)
		{
			expected.push_back(i);
		}
		else
		{
			REQUIRE(map.erase(i) == 1);
		}
	}
	REQUIRE(map.size() == expected.size());

	auto const check_keys = [&](std::vector<size_t> keys)
	{
		std::ranges::sort(keys);
		REQUIRE(keys == expected);
	};

	// Mutable iterators, modifying the values.
	{
		std::vector<size_t> keys;
		for (auto it = map.begin(); it != map.end(); ++it)
		{
			REQUIRE(it->value == it->key);
			(*it).value = it->key + 1;
			keys.push_back(it->key);
		}
		check_keys(keys);
	}

	// Const iterators see the modified values.
	{
		std::vector<size_t> keys;
		map_type const& const_map = map;
		for (auto it = const_map.begin(); it != const_map.end(); ++it)
		{
			REQUIRE(it->value == it->key + 1);
			keys.push_back(it->key);
		}
		check_keys(keys);
	}

	{
		std::vector<size_t> keys;
		for (auto it = map.cbegin(); it != map.cend(); ++it)
		{
			keys.push_back(it->key);
		}
		check_keys(keys);
	}

	{
		std::vector<size_t> keys;
		for (auto const& element : map)
		{
			keys.push_back(element.key);
		}
		check_keys(keys);
	}

	// Post-increment returns the iterator before the increment.
	{
		std::vector<size_t> keys;
		for (auto it = map.begin(); it != map.end();)
		{
			auto const old = it++;
			REQUIRE(old != it);
			keys.push_back(old->key);
		}
		check_keys(keys);
	}

	{
		std::vector<size_t> keys;
		for (auto it = std::as_const(map).begin(); it != map.end();)
		{
			auto const old = it++;
			REQUIRE(old != it);
			keys.push_back(old->key);
		}
		check_keys(keys);
	}

	// A mutable iterator converts to an equal const iterator.
	typename map_type::const_iterator const it = map.begin();
	REQUIRE(it == std::as_const(map).begin());
	REQUIRE((it == map.end()) == expected.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map single element iterators reach the end when incremented",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;
	for (size_t i = 0; i < 10; ++i)
	{
		REQUIRE(map.insert(i, i * 10).inserted);
	}

	auto const check = [&](auto const find)
	{
		{
			auto it = find(static_cast<size_t>(5));
			REQUIRE(it != map.end());

			auto& result = ++it;
			REQUIRE(&result == &it);
			REQUIRE(it == map.end());
		}

		{
			auto it = find(static_cast<size_t>(5));
			auto const old = it++;
			REQUIRE(it == map.end());
			REQUIRE(old != map.end());
			REQUIRE(old->key == 5);
			REQUIRE(old->value == 50);
		}
	};

	check([&](size_t const key) { return map.find(key); });
	check([&](size_t const key) { return std::as_const(map).find(key); });
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map is unchanged when constructing an element throws",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	struct throwing_value
	{
		// Long enough not to fit in the small string buffer, so that ASan detects destroying it twice.
		std::string string;

		explicit throwing_value(bool const do_throw)
			: string(40, 'x')
		{
			if (do_throw)
			{
				throw std::runtime_error("throwing_value");
			}
		}
	};

	using map_type = typename TestType::template type<size_t, throwing_value>;

	size_t const count = 100;

	// Throw before every successful insert, so that some throws happen right after growing.
	map_type map;
	for (size_t i = 0; i < count; ++i)
	{
		CHECK_THROWS_AS(map.try_emplace(count + i, true), std::runtime_error);
		REQUIRE(map.size() == i);
		REQUIRE(!map.contains(count + i));

		REQUIRE(map.try_emplace(i, false).inserted);
	}

	REQUIRE(map.size() == count);
	REQUIRE(test::iteration_count(map) == count);

	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(map.contains(i));
		REQUIRE(!map.contains(count + i));
	}
}

template<typename Map>
void check_memory_reuse_after_destruction(auto const make_value)
{
	struct bytes
	{
#if __INTELLISENSE__
		// https://developercommunity.visualstudio.com/t/C-IntelliSense-fails-for-the-whole-fil/11188273
		unsigned char data[1];
#else
		unsigned char data[sizeof(Map)];
#endif
	};

	// The largest count exceeds the local capacity, so that the table grows out of its local
	// storage.
	size_t const count = GENERATE(as<size_t>(), 0, 1, 100);

	enum class source { inserted, move_constructed, move_assigned, move_assigned_over_grown };
	source const how = GENERATE(
		source::inserted,
		source::move_constructed,
		source::move_assigned,
		source::move_assigned_over_grown);
	CAPTURE(count, how);

	Map other;
	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(other.insert(i, make_value(i)).inserted);
	}

	std::variant<Map, bytes> variant;
	switch (how)
	{
	case source::inserted:
		std::get<0>(variant) = Map();
		for (size_t i = 0; i < count; ++i)
		{
			REQUIRE(std::get<0>(variant).insert(i, make_value(i)).inserted);
		}
		break;

	case source::move_constructed:
		variant.template emplace<0>(vsm_move(other));
		break;

	case source::move_assigned:
		std::get<0>(variant) = vsm_move(other);
		break;

	case source::move_assigned_over_grown:
		// The target has grown out of its local storage before the assignment.
		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(std::get<0>(variant).insert(1000 + i, make_value(i)).inserted);
		}
		std::get<0>(variant) = vsm_move(other);
		break;
	}
	REQUIRE(std::get<0>(variant).size() == count);

	// Destroys the table and reuses its memory.
	bytes& b = variant.template emplace<1>();
	std::ranges::fill(b.data, static_cast<unsigned char>(0xAB));
	REQUIRE(std::ranges::all_of(b.data, [](unsigned char const c) { return c == 0xAB; }));
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map memory can be reused after the table is destroyed",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	SECTION("trivially destructible values")
	{
		check_memory_reuse_after_destruction<typename TestType::template type<size_t, size_t>>(
			[](size_t const i) { return i; });
	}

	SECTION("non-trivially destructible values")
	{
		check_memory_reuse_after_destruction<typename TestType::template type<size_t, std::string>>(
			[](size_t const i) { return std::to_string(i); });
	}
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map clogged with tombs is rehashed in place",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, std::string>;

	// Long enough to be allocated, so that lost or duplicated elements are detected.
	auto const value = [](size_t const key)
	{
		return std::string(32, 'x') + std::to_string(key);
	};

	// 28 fits in the local storage of the small map.
	size_t const capacity = GENERATE(as<size_t>(), 28, 112);
	CAPTURE(capacity);

	map_type map;

	// Keys [first_key, next_key) are in the map.
	size_t first_key = 0;
	size_t next_key = 0;

	auto const insert = [&]()
	{
		size_t const key = next_key++;
		REQUIRE(map.insert(key, value(key)).inserted);
	};

	auto const erase = [&]()
	{
		REQUIRE(map.erase(first_key++) == 1);
	};

	while (map.capacity() < capacity)
	{
		insert();
	}
	REQUIRE(map.capacity() == capacity);

	// Fill the table, so that erasing leaves tombs.
	while (map.size() < capacity)
	{
		insert();
	}
	while (map.size() > capacity / 2)
	{
		erase();
	}

	// Inserting new keys uses up the free slots. A table that is at most half full is then
	// rehashed in place instead of growing.
	for (size_t i = 0; i < 20 * capacity; ++i)
	{
		erase();
		insert();
		REQUIRE(map.capacity() == capacity);
	}

	REQUIRE(map.size() == next_key - first_key);
	REQUIRE(test::iteration_count(map) == map.size());

	for (size_t key = 0; key < next_key; ++key)
	{
		auto const* const element = map.find_ptr(key);

		if (key < first_key)
		{
			REQUIRE(element == nullptr);
		}
		else
		{
			REQUIRE(element != nullptr);
			REQUIRE(element->value == value(key));
		}
	}
}

TEMPLATE_TEST_CASE_SIG(
	"swiss_map rehashed in place moves elements back towards their home group",
	"[hash_table][swiss_table][swiss_map]",
	((size_t Capacity), Capacity),
	0, 56)
{
	// Without hashing, a key is its own hash: the probe sequence starts at slot (key >> 7) & 63, and
	// the low 7 bits are stored in the control byte.
	using map_type = small_swiss_map<
		size_t,
		std::string,
		Capacity,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity>;

	// Long enough to be allocated, so that lost or duplicated elements are detected.
	auto const value = [](size_t const key)
	{
		return std::string(32, 'x') + std::to_string(key);
	};

	// Distinct control bytes, so that an element left in a slot marked for another one is not found.
	auto const key = [](size_t const home, size_t const i)
	{
		return (home + 64 * i) << 7 | i;
	};

	map_type map;
	map.reserve(56);
	REQUIRE(map.capacity() == 56); // 63 slots.

	// With groups of 16 slots, the probe sequence of home 48 visits slots 48-62, 0-15, 32-47 and
	// 16-31, so the table is filled in that order.
	for (size_t i = 0; i < 56; ++i)
	{
		REQUIRE(map.insert(key(48, i), value(i)).inserted);
	}

	// Each erased slot is in a full window and becomes a tomb, so no free slots are regained.
	for (size_t i = 0; i < 3; ++i)
	{
		REQUIRE(map.erase(key(48, i)) == 1);
	}
	for (size_t i = 31; i < 56; ++i)
	{
		REQUIRE(map.erase(key(48, i)) == 1);
	}
	REQUIRE(map.size() == 28);

	// The first free slot for home 25 is an empty one. The table, which is half full, is rehashed
	// in place: the elements in slots 0-2 move into the empty slots 48-50, and the next one swaps
	// places with an element yet to be rehashed.
	REQUIRE(map.insert(key(25, 0), value(1000)).inserted);
	REQUIRE(map.capacity() == 56);

	REQUIRE(map.size() == 29);
	REQUIRE(test::iteration_count(map) == 29);

	for (size_t i = 0; i < 56; ++i)
	{
		auto const* const element = map.find_ptr(key(48, i));

		if (i < 3 || i >= 31)
		{
			REQUIRE(element == nullptr);
		}
		else
		{
			REQUIRE(element != nullptr);
			REQUIRE(element->value == value(i));
		}
	}

	auto const* const element = map.find_ptr(key(25, 0));
	REQUIRE(element != nullptr);
	REQUIRE(element->value == value(1000));
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map tables can be swapped",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, std::string>;

	// Long enough to be allocated, so that lost or duplicated elements are detected.
	auto const value = [](char const table, size_t const i)
	{
		return std::string(32, table) + std::to_string(i);
	};

	// Both tables use the same keys, so that their local tables have elements in the same slots.
	// The largest count exceeds the local capacity, so that the table grows out of its local
	// storage.
	size_t const lhs_count = GENERATE(as<size_t>(), 0, 3, 100);
	size_t const rhs_count = GENERATE(as<size_t>(), 0, 5, 100);
	CAPTURE(lhs_count, rhs_count);

	map_type lhs;
	for (size_t i = 0; i < lhs_count; ++i)
	{
		REQUIRE(lhs.insert(i, value('l', i)).inserted);
	}

	map_type rhs;
	for (size_t i = 0; i < rhs_count; ++i)
	{
		REQUIRE(rhs.insert(i, value('r', i)).inserted);
	}

	lhs.swap(rhs);

	auto const check = [&](map_type& map, char const table, size_t const count)
	{
		REQUIRE(map.size() == count);
		REQUIRE(test::iteration_count(map) == count);

		for (size_t i = 0; i < count; ++i)
		{
			auto const e = map.find_ptr(i);
			REQUIRE(e != nullptr);
			CHECK(e->value == value(table, i));
		}
		for (size_t i = count; i < 100; ++i)
		{
			CHECK(!map.contains(i));
		}

		// The table remains usable, including growth.
		for (size_t i = count; i < count + 100; ++i)
		{
			REQUIRE(map.insert(i, value(table, i)).inserted);
		}
		for (size_t i = 0; i < count + 100; ++i)
		{
			REQUIRE(map.contains(i));
		}
	};

	check(lhs, 'r', rhs_count);
	check(rhs, 'l', lhs_count);
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map at throws for an absent key",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;
	REQUIRE(map.insert(static_cast<size_t>(1), 10u).inserted);

	CHECK(map.at(static_cast<size_t>(1)) == 10u);
	CHECK_THROWS_AS(map.at(static_cast<size_t>(2)), std::out_of_range);

	map_type const& const_map = map;
	CHECK(const_map.at(static_cast<size_t>(1)) == 10u);
	CHECK_THROWS_AS(const_map.at(static_cast<size_t>(2)), std::out_of_range);
}

TEMPLATE_LIST_TEST_CASE(
	"swiss_map reserve beyond max_size throws",
	"[hash_table][swiss_table][swiss_map]",
	map_types)
{
	using map_type = typename TestType::template type<size_t, size_t>;

	map_type map;
	REQUIRE(map.insert(static_cast<size_t>(1), 10u).inserted);
	size_t const capacity = map.capacity();

	size_t const max_size = map.max_size();
	size_t const min_capacity = GENERATE_COPY(max_size + 1, std::numeric_limits<size_t>::max());
	CAPTURE(min_capacity);

	CHECK_THROWS_AS(map.reserve(min_capacity), std::length_error);

	// The table is unchanged.
	CHECK(map.capacity() == capacity);
	CHECK(map.size() == 1);
	CHECK(map.at(static_cast<size_t>(1)) == 10u);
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

template<typename Map, typename Key>
concept can_find = requires (Map const& map, Key const& key) { map.find(key); };

// If the key type is trivially copyable, keys which are implicitly convertible to it are
// accepted. They are converted in the caller, so that the caller's conversion warnings apply.
static_assert(can_find<swiss_map<uint32_t, size_t>, uint32_t>);
static_assert(can_find<swiss_map<uint32_t, size_t>, uint8_t>);
static_assert(can_find<swiss_map<uint32_t, size_t>, int32_t>);
static_assert(can_find<swiss_map<uint32_t, size_t>, uint64_t>);
static_assert(can_find<swiss_map<uint8_t, size_t>, int>);

// Strings and arrays are normalized to array views, which share the key concept T[], so they are
// used without conversion.
static_assert(can_find<swiss_map<std::string, size_t>, std::string>);
static_assert(can_find<swiss_map<std::string, size_t>, std::string_view>);
static_assert(can_find<swiss_map<std::string, size_t>, char[4]>);
static_assert(can_find<swiss_map<std::string, size_t>, std::vector<char>>);
static_assert(can_find<swiss_map<std::string, size_t>, std::array<char, 4>>);
static_assert(can_find<swiss_map<std::vector<int>, size_t>, std::array<int, 3>>);

// Other keys are rejected, including keys which would have to be converted to a key type which is
// not trivially copyable.
static_assert(!can_find<swiss_map<std::string, size_t>, char const*>);
static_assert(!can_find<swiss_map<std::string, size_t>, std::wstring_view>);
static_assert(!can_find<swiss_map<std::vector<int>, size_t>, int[3]>);
static_assert(!can_find<swiss_map<std::vector<int>, size_t>, std::vector<long>>);

TEST_CASE(
	"swiss_map with string keys can be accessed with lookup keys of other string types",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::string, size_t> map;
	REQUIRE(map.insert(std::string("abc"), 10u).inserted);

	auto const check = [&](auto const& key)
	{
		auto const* const element = map.find_ptr(key);
		REQUIRE(element != nullptr);
		REQUIRE(element->value == 10u);
	};

	check(std::string("abc"));
	check(std::string_view("abc"));
	check("abc");
	check(std::vector<char>{ 'a', 'b', 'c' });
	check(std::array<char, 3>{ 'a', 'b', 'c' });

	REQUIRE(map.find_ptr(std::string_view("ab")) == nullptr);
	REQUIRE(map.find_ptr("abcd") == nullptr);

	CHECK(map.at(std::string_view("abc")) == 10u);
	CHECK_THROWS_AS(map.at(std::string_view("ab")), std::out_of_range);

	auto const& const_map = map;
	CHECK(const_map.at(std::string_view("abc")) == 10u);
	CHECK_THROWS_AS(const_map.at(std::string_view("ab")), std::out_of_range);
}

TEST_CASE(
	"swiss_map with vector keys can be accessed with lookup keys of other array types",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::vector<int>, size_t> map;
	REQUIRE(map.insert(std::vector<int>{ 1, 2, 3 }, 10u).inserted);

	REQUIRE(map.find_ptr(std::array<int, 3>{ 1, 2, 3 }) != nullptr);
	REQUIRE(map.find_ptr(std::array<int, 2>{ 1, 2 }) == nullptr);
}

TEST_CASE(
	"swiss_map try_emplace constructs the value explicitly",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::string, std::string> map;

	// Long enough not to fit in the small string buffer.
	std::string const key(40, 'k');
	std::string const value_1(40, '1');
	std::string const value_2(40, '2');

	REQUIRE(map.try_emplace(key, std::string_view(value_1)).inserted);
	REQUIRE(!map.try_emplace(key, std::string_view(value_2)).inserted);

	REQUIRE(map.size() == 1);
	REQUIRE(map.begin()->key == key);
	REQUIRE(map.begin()->value == value_1);
}

TEST_CASE(
	"swiss_map elements can be erased with a lookup key of a different type",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::string, size_t> map;

	// Long enough not to fit in the small string buffer.
	std::string const key(40, 'x');
	REQUIRE(map.insert(key, 10u).inserted);

	REQUIRE(map.erase(std::string_view(key)) == 1);
	REQUIRE(map.empty());
}

TEST_CASE(
	"swiss_map keys of other types are converted to the key type",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<size_t, size_t> map;

	REQUIRE(map.insert(1u, 10u).inserted);
	REQUIRE(!map.insert(static_cast<size_t>(1), 20u).inserted);
	REQUIRE(!map.insert(static_cast<uint8_t>(1)).inserted);
	REQUIRE(!map.try_emplace(static_cast<uint8_t>(1), 30u).inserted);
	REQUIRE(map.size() == 1);

	auto const check = [&](size_t const value)
	{
		REQUIRE(map.find_ptr(1u) != nullptr);
		REQUIRE(map.find_ptr(1u)->value == value);
		REQUIRE(map.at(1u) == value);
		REQUIRE(*map.at_ptr(1u) == value);
		REQUIRE(map.at_unchecked(1u) == value);
		REQUIRE(map.count(1u) == 1);
		REQUIRE(map.contains(static_cast<uint8_t>(1)));
		REQUIRE(!map.contains(2u));
	};
	check(10);

	REQUIRE(!map.insert_or_assign(1u, 40u).inserted);
	check(40);

	// The element is stored with the hash of the key type, so it is still found after a rehash.
	size_t const capacity = map.capacity();
	for (size_t i = 100; map.capacity() == capacity; ++i)
	{
		REQUIRE(map.insert(i, i).inserted);
	}
	check(40);

	REQUIRE(map.find(1u) != map.end());
	REQUIRE(map.erase(2u) == 0);
	REQUIRE(map.erase(1u) == 1);
	REQUIRE(map.find(1u) == map.end());
}

TEST_CASE(
	"swiss_map with 8-bit keys can be accessed with int keys",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<uint8_t, size_t> map;

	REQUIRE(map.insert(0, 10u).inserted);
	REQUIRE(!map.insert(0, 20u).inserted);
	REQUIRE(map.find(0) != map.end());
	REQUIRE(map.find(0)->value == 10u);
	REQUIRE(map.find(1) == map.end());
	REQUIRE(map.erase(0) == 1);
	REQUIRE(map.find(0) == map.end());
}

TEST_CASE(
	"swiss_map with string keys can be accessed with keys of the key type",
	"[hash_table][swiss_table][swiss_map]")
{
	swiss_map<std::string, size_t> map;

	std::string const key = "abc";
	REQUIRE(map.insert(key, 10u).inserted);
	REQUIRE(!map.insert(std::string("abc"), 20u).inserted);
	REQUIRE(!map.try_emplace(key, 30u).inserted);
	REQUIRE(map.size() == 1);

	REQUIRE(map.find(key) != map.end());
	REQUIRE(map.find_ptr(key) != nullptr);
	REQUIRE(map.at(key) == 10u);
	REQUIRE(*map.at_ptr(key) == 10u);
	REQUIRE(map.at_unchecked(key) == 10u);
	REQUIRE(map.count(key) == 1);
	REQUIRE(map.contains(key));

	REQUIRE(!map.insert_or_assign(key, 40u).inserted);
	REQUIRE(map.at(key) == 40u);

	REQUIRE(map.erase(key) == 1);
	REQUIRE(map.empty());
}

template<typename Map, typename... Args>
concept can_insert = requires (Map& map, Args&&... args) { map.insert(vsm_forward(args)...); };

template<typename Map, typename... Args>
concept can_try_emplace = requires (Map& map, Args&&... args) { map.try_emplace(vsm_forward(args)...); };

template<typename Map, typename... Args>
concept can_insert_or_assign = requires (Map& map, Args&&... args) { map.insert_or_assign(vsm_forward(args)...); };

using string_map = swiss_map<std::string, size_t>;

static_assert(can_insert<string_map, std::string, size_t>);
static_assert(can_try_emplace<string_map, std::string, size_t>);
static_assert(can_insert_or_assign<string_map, std::string, size_t>);

// std::string is only explicitly constructible from std::string_view, so a std::string_view key
// can find elements of a map keyed by std::string, but cannot insert them.
static_assert(!can_insert<string_map, std::string_view, size_t>);
static_assert(!can_try_emplace<string_map, std::string_view, size_t>);
static_assert(!can_insert_or_assign<string_map, std::string_view, size_t>);

using vector_map = swiss_map<std::vector<int>, size_t>;

static_assert(!can_insert<vector_map, std::array<int, 3>, size_t>);
static_assert(!can_try_emplace<vector_map, std::array<int, 3>, size_t>);
static_assert(!can_insert_or_assign<vector_map, std::array<int, 3>, size_t>);

using string_value_map = swiss_map<size_t, std::string>;

// Emplacement constructs the value explicitly, so a conversion from std::string_view to std::string
// is valid.
static_assert(can_try_emplace<string_value_map, int, std::string_view>);
static_assert(!can_insert<string_value_map, int, std::string_view>);
static_assert(!can_insert_or_assign<string_value_map, int, std::string_view>);

using uint8_map = swiss_map<uint8_t, size_t>;

static_assert(can_insert<uint8_map, int, size_t>);
static_assert(can_try_emplace<uint8_map, int, size_t>);
static_assert(can_insert_or_assign<uint8_map, int, size_t>);

// Returns four times the requested size, up to max_size, and checks that each deallocation passes
// a size between the requested and the returned one.
struct oversizing_allocator
{
	static constexpr bool is_propagatable = true;

	struct sizes
	{
		size_t requested;
		size_t returned;
	};

	static inline std::unordered_map<void*, sizes> s_allocations;
	static inline size_t s_bad_deallocations = 0;

	[[nodiscard]] allocation allocate(size_t const min_size, size_t const max_size) const noexcept
	{
		size_t const size = std::max(min_size, std::min(max_size, min_size * 4));
		void* const storage = ::operator new(size, std::nothrow);

		if (storage != nullptr)
		{
			s_allocations.emplace(storage, sizes{ min_size, size });
		}

		return allocation(storage, size);
	}

	void deallocate(allocation const allocation) const noexcept
	{
		auto const it = s_allocations.find(allocation.storage);

		if (it == s_allocations.end())
		{
			++s_bad_deallocations;
			return;
		}

		auto const [requested, returned] = it->second;
		if (allocation.size < requested || allocation.size > returned)
		{
			++s_bad_deallocations;
		}

		::operator delete(allocation.storage, returned);
		s_allocations.erase(it);
	}
};

TEMPLATE_TEST_CASE_SIG(
	"swiss_map uses the extra space of an oversized allocation",
	"[hash_table][swiss_table][swiss_map]",
	((size_t Capacity), Capacity),
	0, 15)
{
	using map_type = small_swiss_map<
		size_t,
		std::string,
		Capacity,
		default_key_selector,
		oversizing_allocator>;

	using default_map_type = small_swiss_map<size_t, std::string, Capacity>;

	// Long enough to be allocated, so that lost or duplicated elements are detected.
	auto const value = [](size_t const key)
	{
		return std::string(32, 'x') + std::to_string(key);
	};

	oversizing_allocator::s_bad_deallocations = 0;

	{
		map_type map;
		default_map_type default_map;

		// The extra space puts the table ahead of the default one by at least one growth step
		// after each allocation, until the default one catches up by growing.
		bool larger = false;
		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(map.insert(i, value(i)).inserted);
			REQUIRE(default_map.insert(i, value(i)).inserted);

			REQUIRE(map.capacity() >= default_map.capacity());
			larger |= map.capacity() > default_map.capacity();
		}
		CHECK(larger);

		map_type reserved;
		default_map_type default_reserved;
		reserved.reserve(1000);
		default_reserved.reserve(1000);
		CHECK(reserved.capacity() > default_reserved.capacity());

		// Moving, swapping and destroying deallocate storage allocated for other tables.
		map_type moved(vsm_move(map));
		reserved = vsm_move(moved);

		// NOLINTNEXTLINE(clang-analyzer-cplusplus.Move)
		map.swap(reserved);
		reserved.clear();

		REQUIRE(map.size() == 100);
		for (size_t i = 0; i < 100; ++i)
		{
			auto const* const element = map.find_ptr(i);
			REQUIRE(element != nullptr);
			REQUIRE(element->value == value(i));
		}
	}

	CHECK(oversizing_allocator::s_allocations.empty());
	CHECK(oversizing_allocator::s_bad_deallocations == 0);
}

} // namespace
