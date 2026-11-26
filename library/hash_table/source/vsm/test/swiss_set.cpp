#include <vsm/swiss_set.hpp>

#include <vsm/test/iteration_count.hpp>

#include <catch2/catch_all.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

using namespace vsm;

TEST_CASE("swiss_table lookups probe past full groups", "[hash_table][swiss_table]")
{
	// With the identity hasher, keys below 128 all have the same H1 (hash >> 7), so they share
	// one probe sequence and fill several groups starting at the same offset.
	swiss_set<
		size_t,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity> set;

	size_t const count = 64;
	set.reserve(1000);

	for (size_t k = 0; k < count; ++k)
	{
		REQUIRE(set.insert(k).inserted);
	}

	for (size_t k = 0; k < count; ++k)
	{
		REQUIRE(set.contains(k));
	}

	for (size_t k = count; k < 128; ++k)
	{
		REQUIRE(!set.contains(k));
	}
}

TEST_CASE("swiss_table erase inside a full window leaves a tomb", "[hash_table][swiss_table]")
{
	// With the identity hasher, keys below 128 all probe from offset 0. The first group fills slots
	// [0, G), and key G probes on to the next group and lands in slot G. Erasing an element from
	// the middle of the first group must leave a tomb, not an empty slot. The window through it was
	// full when key G was inserted, so an empty slot there would end the probing for key G in the
	// first group.

	using set_type = swiss_set<
		size_t,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity>;

	size_t const max_count = 64;

	for (size_t count = 1; count <= max_count; ++count)
	{
		for (size_t erased = 0; erased < count; ++erased)
		{
			CAPTURE(count, erased);

			set_type set;
			set.reserve(1000);

			for (size_t k = 0; k < count; ++k)
			{
				REQUIRE(set.insert(k).inserted);
			}

			REQUIRE(set.erase(erased));

			for (size_t k = 0; k < count; ++k)
			{
				CAPTURE(k);
				REQUIRE(set.contains(k) == (k != erased));
			}
		}
	}
}

TEST_CASE("swiss_table full tombs", "[hash_table][swiss_table]")
{
	swiss_set<
		size_t,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity> set;

	for (size_t i = 0; i < 16; ++i)
	{
		size_t const k = i << 7;
		REQUIRE(set.insert(k).inserted);
		REQUIRE(set.erase(k));
	}
}

TEST_CASE("swiss_table iteration reaches the first and last slots", "[hash_table][swiss_table]")
{
	using set_type = swiss_set<
		size_t,
		default_key_selector,
		default_allocator,
		/* Hasher: */ std::identity>;

	// With the identity hasher, the home slot of a key is (key >> 7) masked by the slot count minus
	// one, which is all ones. Key 0 goes to the first slot, and last_key to the last slot, whatever
	// the slot count.
	size_t const first_key = 0;
	size_t const last_key = ((std::numeric_limits<size_t>::max() >> 7) - 1) << 7;

	std::vector<std::vector<size_t>> const cases =
	{
		{},
		{ first_key },
		{ last_key },
		{ first_key, last_key },
	};

	for (bool const with_tombs : { false, true })
	{
		for (std::vector<size_t> const& keys : cases)
		{
			CAPTURE(with_tombs, keys);

			// Large enough that, besides the first and last slots, nearly every group is free.
			set_type set;
			set.reserve(1000);

			// Keys with the home slots 1-200, erased again, leaving tombs or empty slots.
			if (with_tombs)
			{
				for (size_t i = 1; i <= 200; ++i)
				{
					REQUIRE(set.insert(i << 7).inserted);
				}
			}

			for (size_t const key : keys)
			{
				REQUIRE(set.insert(key).inserted);
			}

			if (with_tombs)
			{
				for (size_t i = 1; i <= 200; ++i)
				{
					REQUIRE(set.erase(i << 7) == 1);
				}
			}

			REQUIRE(set.size() == keys.size());

			// Iteration is in slot order.
			std::vector<size_t> visited;
			for (auto it = set.begin(); it != set.end(); ++it)
			{
				visited.push_back(*it);
			}
			REQUIRE(visited == keys);
		}
	}
}

TEST_CASE(
	"swiss_set keys of other types are converted to the key type",
	"[hash_table][swiss_table][swiss_set]")
{
	swiss_set<size_t> set;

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

namespace {

struct person
{
	static inline size_t s_constructions = 0;

	std::string name;

	person(std::string n) // implicit
		: name(std::move(n))
	{
		++s_constructions;
	}
};

struct person_by_name
{
	std::string const& operator()(person const& p) const
	{
		return p.name;
	}
};

struct person_by_name_generic
{
	template<typename T>
	decltype(auto) operator()(T const& p) const
	{
		return (p.name);
	}
};

struct person_ref
{
	std::string const* name;
};

struct person_by_name_tagged
{
	std::string const& operator()(homogeneous_key_t, key_ref<person> const p) const
	{
		return p.get().name;
	}

	std::string const& operator()(heterogeneous_key_t, key_ref<person_ref> const p) const
	{
		return *p.get().name;
	}
};

std::string long_name(size_t const i)
{
	return std::string(40, 'x') + std::to_string(i);
}

template<typename Set>
void insert_people(Set& set, size_t const count)
{
	for (size_t i = 0; i < count; ++i)
	{
		REQUIRE(set.insert(person(long_name(i))).inserted);
	}
}

template<typename Set, typename... Args>
concept can_insert = requires (Set& set, Args&&... args) { set.insert(vsm_forward(args)...); };

template<typename Set, typename... Args>
concept can_insert_or_assign = requires (Set& set, Args&&... args) { set.insert_or_assign(vsm_forward(args)...); };

template<typename Set, typename... Args>
concept can_emplace = requires (Set& set, Args&&... args) { set.emplace(vsm_forward(args)...); };

template<typename Set, typename... Args>
concept can_emplace_or_assign = requires (Set& set, Args&&... args) { set.emplace_or_assign(vsm_forward(args)...); };

// std::string is only explicitly constructible from std::string_view, so a std::string_view key
// can find elements of a set of std::string, but cannot insert them.
using string_set = swiss_set<std::string>;

static_assert(can_insert<string_set, std::string>);
static_assert(can_insert_or_assign<string_set, std::string>);

static_assert(!can_insert<string_set, std::string_view>);
static_assert(!can_insert_or_assign<string_set, std::string_view>);

// A std::array key can find elements of a set of std::vector, but cannot construct them.
using vector_set = swiss_set<std::vector<int>>;

static_assert(can_insert<vector_set, std::vector<int>>);
static_assert(can_insert_or_assign<vector_set, std::vector<int>>);

static_assert(!can_insert<vector_set, std::array<int, 3>>);
static_assert(!can_insert_or_assign<vector_set, std::array<int, 3>>);

// Emplacement constructs the value explicitly, so a conversion from std::string_view to std::string
// is valid.
static_assert(can_emplace<string_set, std::string_view>);
static_assert(can_emplace_or_assign<string_set, std::string_view>);

static_assert(!can_emplace<vector_set, std::array<int, 3>>);
static_assert(!can_emplace_or_assign<vector_set, std::array<int, 3>>);

} // namespace

TEST_CASE(
	"swiss_set lookup keys are not converted to the element type for key selection",
	"[hash_table][swiss_table]")
{
	swiss_set<person, person_by_name> set;
	insert_people(set, 100);

	// The selector takes a person, which a std::string converts to implicitly. Selecting through
	// that conversion would select from a temporary person (and use a dangling reference).
	size_t const s_constructions = person::s_constructions;
	for (size_t i = 0; i < 100; ++i)
	{
		REQUIRE(set.contains(long_name(i)));
	}
	REQUIRE(!set.contains(long_name(100)));
	REQUIRE(person::s_constructions == s_constructions);
}

TEST_CASE(
	"swiss_set lookup keys of other types are not passed to an unconstrained key selector",
	"[hash_table][swiss_table]")
{
	swiss_set<person, person_by_name_generic> set;
	insert_people(set, 100);

	for (size_t i = 0; i < 100; ++i)
	{
		REQUIRE(set.contains(long_name(i)));
	}
	REQUIRE(!set.contains(long_name(100)));
}

TEST_CASE(
	"swiss_set key selectors can opt in with key tags",
	"[hash_table][swiss_table]")
{
	// The homogeneous overload is also used for the stored keys, e.g. when rehashing.
	swiss_set<person, person_by_name_tagged> set;
	insert_people(set, 100);

	for (size_t i = 0; i < 100; ++i)
	{
		std::string const name = long_name(i);
		REQUIRE(set.contains(person(name)));
		REQUIRE(set.contains(name));
		REQUIRE(set.contains(person_ref{ &name }));
	}

	std::string const absent = long_name(100);
	REQUIRE(!set.contains(person_ref{ &absent }));
}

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
	small_swiss_set<throwing_element, 0, throwing_element_by_key>,
	small_swiss_set<throwing_element, 15, throwing_element_by_key>
>;

} // namespace

TEMPLATE_LIST_TEST_CASE(
	"swiss_set is unchanged when constructing an element throws",
	"[hash_table][swiss_table][swiss_set]",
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
	"swiss_set reserving max_size requests storage for max_size elements",
	"[hash_table][swiss_table][swiss_set]")
{
	SECTION("1 byte elements")
	{
		check_max_size_storage<swiss_set<char, default_key_selector, recording_failing_allocator>>();
	}

	SECTION("1024 byte elements")
	{
		check_max_size_storage<swiss_set<std::array<char, 1024>, default_key_selector, recording_failing_allocator>>();
	}
}
