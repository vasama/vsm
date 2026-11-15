#include <vsm/swiss_set.hpp>

#include <catch2/catch_all.hpp>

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
