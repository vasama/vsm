#include <vsm/array_view.hpp>
#include <vsm/default_hash.hpp>
#include <vsm/hash/standard.hpp>

#include <catch2/catch_all.hpp>

#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

using namespace vsm;

namespace {

template<typename T>
size_t h(T const& value)
{
	return default_hasher()(value);
}

TEST_CASE("Equal sequences of different types hash equally", "[hash]")
{
	std::string const string = "hello";

	size_t const expected = h(string);
	CHECK(h(std::string_view(string)) == expected);
	CHECK(h(std::vector<char>(string.begin(), string.end())) == expected);
	CHECK(h(std::array<char, 5>{ 'h', 'e', 'l', 'l', 'o' }) == expected);
	CHECK(h(array_view<char>(string.data(), string.size())) == expected);
}

using state = basic_hasher_state<xxhash, default_hash_policy>;

// C arrays are not hashable. In particular, they must not decay to pointers and be hashed by address.
static_assert(!hash_appendable_to<char[5], state>);
static_assert(!hash_appendable_to<int const[3], state>);
static_assert(hash_appendable_to<char const*, state>);

TEST_CASE("Sequences in composites are hashed suffix-free", "[hash]")
{
	using pair = std::pair<std::string, std::string>;
	CHECK(h(pair("ab", "c")) != h(pair("a", "bc")));
	CHECK(h(pair("", "ab")) != h(pair("ab", "")));

	using vector_tuple = std::tuple<std::vector<int>, std::vector<int>>;
	CHECK(h(vector_tuple({ 1, 2 }, { 3 })) != h(vector_tuple({ 1 }, { 2, 3 })));

	std::vector<std::string> const v1 = { "ab", "c" };
	std::vector<std::string> const v2 = { "a", "bc" };
	CHECK(h(v1) != h(v2));
}

TEST_CASE("Ordered associative containers are hashed in order", "[hash]")
{
	std::set<int> const set = { 3, 1, 2 };
	std::set<int> reversed;
	for (int i = 3; i > 0; --i)
	{
		reversed.insert(i);
	}

	CHECK(h(set) == h(reversed));
	CHECK(h(set) == h(std::vector<int>{ 1, 2, 3 }));
	CHECK(h(std::multiset<int>{ 2, 1, 2 }) == h(std::vector<int>{ 1, 2, 2 }));
	CHECK(h(std::multiset<int>{ 1, 2 }) != h(std::multiset<int>{ 1, 2, 2 }));

	using map = std::map<int, std::string>;
	CHECK(h(map{ { 2, "b" }, { 1, "a" } }) == h(map{ { 1, "a" }, { 2, "b" } }));
	CHECK(h(map{ { 1, "a" } }) != h(map{ { 1, "b" } }));
	CHECK(h(std::multimap<int, int>{ { 1, 2 }, { 1, 3 } }) != h(std::multimap<int, int>{ { 1, 2 } }));

	using pair_vector = std::vector<std::pair<int, std::string>>;
	CHECK(h(map{ { 1, "a" }, { 2, "b" } }) == h(pair_vector{ { 1, "a" }, { 2, "b" } }));

	// Each container appends its size, so the split between the two sets is part of the hash.
	using set_pair = std::pair<std::set<int>, std::set<int>>;
	CHECK(h(set_pair({ 1, 2 }, { 3 })) != h(set_pair({ 1 }, { 2, 3 })));
}

#if __cpp_lib_flat_set && __cpp_lib_flat_map
TEST_CASE("Flat associative containers hash like their node-based counterparts", "[hash]")
{
	std::flat_set<int> const flat_set = { 3, 1, 2 };
	CHECK(h(flat_set) == h(std::set<int>{ 1, 2, 3 }));
	CHECK(h(std::flat_multiset<int>{ 2, 1, 2 }) == h(std::multiset<int>{ 1, 2, 2 }));

	std::flat_map<int, std::string> const flat_map = { { 2, "b" }, { 1, "a" } };
	CHECK(h(flat_map) == h(std::map<int, std::string>{ { 1, "a" }, { 2, "b" } }));
	CHECK(h(flat_map) != h(std::flat_map<int, std::string>{ { 1, "a" }, { 2, "c" } }));

	using multimap = std::flat_multimap<int, int>;
	CHECK(h(multimap{ { 1, 2 }, { 1, 3 } }) == h(std::multimap<int, int>{ { 1, 2 }, { 1, 3 } }));
	CHECK(h(multimap{ { 1, 2 }, { 1, 3 } }) != h(multimap{ { 1, 2 } }));
}
#endif

TEST_CASE("Optionals and variants are hashed suffix-free", "[hash]")
{
	CHECK(h(std::optional<std::string>()) != h(std::optional<std::string>("")));
	CHECK(h(std::optional<int>()) != h(std::optional<int>(0)));

	// Without the engaged flags, both would append only the bytes of 1.
	using tuple = std::tuple<std::optional<int>, std::optional<int>>;
	CHECK(h(tuple(1, std::nullopt)) != h(tuple(std::nullopt, 1)));

	using variant = std::variant<int, unsigned>;
	CHECK(h(variant(0)) != h(variant(0u)));
}

template<typename... Ts>
struct manual
{
	std::tuple<Ts...> values;

	template<typename State>
	friend void tag_invoke(decltype(hash_append), State& state, manual const& m)
	{
		std::apply([&](auto const&... values) { (hash_append(state, values), ...); }, m.values);
	}
};

template<typename... Ts>
size_t h_manual(Ts const&... values)
{
	return h(manual<Ts...>{ { values... } });
}

TEST_CASE("Lengths and discriminators are appended after the data they describe", "[hash]")
{
	std::string const string = "hello";
	CHECK(h(string) == h_manual('h', 'e', 'l', 'l', 'o', size_t(5)));

	CHECK(h(std::optional<int>(5)) == h_manual(5, true));
	CHECK(h(std::optional<int>()) == h_manual(false));

	CHECK(h(std::variant<int, std::string>(5)) == h_manual(5, size_t(0)));
	CHECK(h(std::variant<int, std::string>(string)) == h_manual(string, size_t(1)));
}

} // namespace
