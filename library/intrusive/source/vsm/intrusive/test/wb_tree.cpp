#include <vsm/intrusive/wb_tree.hpp>

#include <vsm/intrusive/test/elements.hpp>
#include <vsm/intrusive/test/tree.hpp>

#include <catch2/catch_all.hpp>

#include <set>
#include <type_traits>

using namespace vsm;
using namespace vsm::intrusive;
using namespace vsm::intrusive::test;

namespace {

struct key_selector
{
	int operator()(element const& node) const
	{
		return node.value;
	}
};

using tree_type = wb_tree<element, key_selector>;

static_assert(std::bidirectional_iterator<tree_type::iterator>);
static_assert(std::bidirectional_iterator<tree_type::const_iterator>);
static_assert(std::ranges::bidirectional_range<tree_type>);
static_assert(std::is_nothrow_move_constructible_v<tree_type>);
static_assert(std::is_nothrow_move_assignable_v<tree_type>);


struct two_trees
{
	std::list<element> list;
	std::set<int> std_tree;
	wb_tree<element, key_selector> vsm_tree;

	auto insert(int const value)
	{
		auto const it = list.insert(list.end(), element(value));

		auto const vsm_result = vsm_tree.insert(*it);
		auto const std_result = std_tree.insert(value);
		REQUIRE(vsm_result.inserted == std_result.second);

		if (!vsm_result.inserted)
		{
			list.erase(it);
		}

		return vsm_result;
	}

	bool erase(int const value)
	{
		auto const vsm_it = vsm_tree.find(value);
		auto const std_it = std_tree.find(value);

		REQUIRE((vsm_it != vsm_tree.end()) == (std_it != std_tree.end()));

		if (vsm_it == vsm_tree.end())
		{
			return false;
		}

		vsm_tree.erase(vsm_it);
		std_tree.erase(std_it);

		return true;
	}

	[[nodiscard]] auto values() const
	{
		return test::values(vsm_tree);
	}

	[[nodiscard]] bool equal() const
	{
		return std::ranges::equal(std_tree, values());
	}
};


TEST_CASE("wb_tree::insert", "[intrusive][wb_tree]")
{
	elements e;

	tree_type set;

	SECTION("123")
	{
		REQUIRE(set.insert(e(1)).inserted);
		REQUIRE(set.insert(e(2)).inserted);
		REQUIRE(set.insert(e(3)).inserted);

		REQUIRE(!set.insert(e(1)).inserted);
		REQUIRE(!set.insert(e(2)).inserted);
		REQUIRE(!set.insert(e(3)).inserted);

		REQUIRE(set.insert(e(-1)).inserted);
		REQUIRE(set.insert(e(-2)).inserted);
		REQUIRE(set.insert(e(-3)).inserted);

		REQUIRE(!set.insert(e(-1)).inserted);
		REQUIRE(!set.insert(e(-2)).inserted);
		REQUIRE(!set.insert(e(-3)).inserted);

		REQUIRE(set.size() == 6);
	}

	SECTION("Pathological case 1")
	{
		REQUIRE(set.insert(e(9)).inserted);
		REQUIRE(set.insert(e(7)).inserted);
		REQUIRE(set.insert(e(5)).inserted);
		REQUIRE(set.insert(e(8)).inserted);
		REQUIRE(set.insert(e(6)).inserted);
		REQUIRE(set.insert(e(2)).inserted);
		REQUIRE(set.insert(e(4)).inserted);
		REQUIRE(set.insert(e(1)).inserted);
		REQUIRE(set.insert(e(3)).inserted);

		REQUIRE(set.size() == 9);
	}

	SECTION("Pathological case 2")
	{
		REQUIRE(set.insert(e(3)).inserted);
		REQUIRE(set.insert(e(2)).inserted);
		REQUIRE(set.insert(e(7)).inserted);
		REQUIRE(set.insert(e(1)).inserted);
		REQUIRE(set.insert(e(4)).inserted);
		REQUIRE(set.insert(e(9)).inserted);
		REQUIRE(set.insert(e(6)).inserted);
		REQUIRE(set.insert(e(8)).inserted);
		REQUIRE(set.insert(e(11)).inserted);
		REQUIRE(set.insert(e(10)).inserted);
		REQUIRE(set.insert(e(5)).inserted);

		REQUIRE(set.size() == 11);
	}
}

TEST_CASE("wb_tree::erase", "[intrusive][wb_tree]")
{
	two_trees trees;

	SECTION("One element tree")
	{
		trees.insert(0);
		REQUIRE(trees.erase(0));
	}

	SECTION("Perfectly balanced, height 5")
	{
		auto const maybe_remove = [&](int const value) -> bool
		{
			if (GENERATE(false, true))
			{
				trees.erase(value);
				return true;
			}
			return false;
		};

		/*
		 *                     8
		 *                    / \
		 *                   /   \
		 *                  /     \
		 *                 /       \
		 *                /         \
		 *               /           \
		 *              /             \
		 *             /               \
		 *            /                 \
		 *           4                  12
		 *          / \                 / \
		 *         /   \               /   \
		 *        /     \             /     \
		 *       /       \           /       \
		 *      2         6         10       14
		 *     / \       / \       / \       / \
		 *    /   \     /   \     /   \     /   \
		 *   1     3   5     7   9    11   13   15
		 */

		// Insert values in breadth-first order to produce the described tree:
		trees.insert(80);
		trees.insert(40);
		trees.insert(120);
		trees.insert(20);
		trees.insert(60);
		trees.insert(100);
		trees.insert(140);
		trees.insert(10);
		trees.insert(30);
		trees.insert(50);
		trees.insert(70);
		trees.insert(90);
		trees.insert(110);
		trees.insert(130);
		trees.insert(150);

		int const base = GENERATE(0, 80);

		SECTION("Remove a leaf")
		{
			REQUIRE(trees.erase(base + GENERATE(1, 3, 5, 7) * 10));
		}

		SECTION("Remove an upper branch")
		{
			int const branch = base + GENERATE(2, 6) * 10;

			// Try with 0, 1 and 2 children removed.
			maybe_remove(branch - 10);
			maybe_remove(branch + 10);

			REQUIRE(trees.erase(branch));
		}

		SECTION("Remove a lower branch")
		{
			auto const maybe_remove_upper_branch = [&](int const value) -> bool
			{
				bool const removed_l = maybe_remove(value - 10);
				bool const removed_r = maybe_remove(value + 10);

				return removed_l && removed_r && maybe_remove(value);
			};

			int const branch = base + 40;

			// Try with [0, 6] children removed.
			maybe_remove_upper_branch(branch - 20);
			maybe_remove_upper_branch(branch + 20);

			REQUIRE(trees.erase(branch));
		}

		SECTION("Remove the root")
		{
			REQUIRE(trees.erase(80));
		}
	}

	REQUIRE(trees.equal());
}

TEST_CASE("wb_tree mass test", "[intrusive][wb_tree]")
{
	elements e;

	auto&& rng = Catch::sharedRng();
	Catch::uniform_integer_distribution distribution(0, std::numeric_limits<int>::max());

	tree_type tree;
	std::set<int> std_tree;

	for (size_t i = 0; i < 10000; ++i)
	{
		int const value = distribution(rng);
		bool const inserted = std_tree.insert(value).second;
		REQUIRE(tree.insert(e(value)).inserted == inserted);
	}

	REQUIRE(std::ranges::equal(std_tree, values(tree)));
}

TEST_CASE("wb_tree::clear", "[intrusive][wb_tree]")
{
	unique_elements e;

	tree_type tree;

	// Insert the same elements twice.

	for (int i = 0; i < 10; ++i)
	{
		tree.insert(e(i));
	}
	tree.clear();
	REQUIRE(tree.empty());

	for (int i = 0; i < 10; ++i)
	{
		tree.insert(e(i));
	}
	tree.clear();
	REQUIRE(tree.empty());
}

TEST_CASE("wb_tree iteration.", "[intrusive][wb_tree]")
{
	elements e;

	tree_type tree;

	for (int const i : std::views::iota(1, 100) | std::views::reverse)
	{
		tree.insert(e(i));
	}

	REQUIRE(std::ranges::equal(std::views::iota(1, 100), values(tree)));
	REQUIRE(std::ranges::equal(
		std::views::iota(1, 100) | std::views::reverse,
		values(tree) | std::views::reverse));

	auto list = tree.flatten();
	REQUIRE(tree.empty());
	REQUIRE(tree.begin() == tree.end());
	REQUIRE(list.size() == 99);
	REQUIRE(std::ranges::equal(std::views::iota(1, 100), values(list)));
	REQUIRE(std::ranges::equal(
		std::views::iota(1, 100) | std::views::reverse,
		values(list) | std::views::reverse));
}

TEST_CASE("wb_tree flatten of an empty tree", "[intrusive][wb_tree]")
{
	tree_type tree;
	auto list = tree.flatten();
	REQUIRE(list.empty());
	REQUIRE(list.begin() == list.end());
	REQUIRE(tree.empty());
}

TEST_CASE("wb_tree can be moved and swapped", "[intrusive][wb_tree]")
{
	check_tree_move_and_swap<tree_type>();
}

TEST_CASE("wb_tree::lower_bound and upper_bound", "[intrusive][wb_tree]")
{
	check_tree_bounds<tree_type>();
}

TEST_CASE("wb_tree::make_iterator", "[intrusive][wb_tree]")
{
	check_tree_make_iterator<tree_type>();
}

TEST_CASE("wb_tree::replace", "[intrusive][wb_tree]")
{
	check_tree_replace<tree_type>();
}

TEST_CASE("wb_tree::select and rank", "[intrusive][wb_tree]")
{
	elements e;

	int const count = GENERATE(1, 2, 3, 7, 20, 100);
	CAPTURE(count);

	tree_type tree;
	tree_type const& const_tree = tree;

	// Insert in a scrambled order (37 is coprime to every count above).
	for (int i = 0; i < count; ++i)
	{
		REQUIRE(tree.insert(e(i * 37 % count)).inserted);
	}

	// Checks that the elements, in order, have the specified values.
	auto const check = [&](std::vector<int> const& values)
	{
		REQUIRE(tree.size() == values.size());
		for (size_t r = 0; r < values.size(); ++r)
		{
			CAPTURE(r);
			REQUIRE(tree.select(r).value == values[r]);
			REQUIRE(&const_tree.select(r) == &tree.select(r));
			REQUIRE(tree.rank(*tree.find(values[r])) == r);
		}
	};

	std::vector<int> values;
	for (int i = 0; i < count; ++i)
	{
		values.push_back(i);
	}
	check(values);

	// Erasing maintains the weights.
	std::vector<int> odd_values;
	for (int const value : values)
	{
		if (value % 2 == 0)
		{
			tree.erase(*tree.find(value));
		}
		else
		{
			odd_values.push_back(value);
		}
	}
	check(odd_values);
}

} // namespace
