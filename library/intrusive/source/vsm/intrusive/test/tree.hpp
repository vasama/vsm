#pragma once

#include <vsm/intrusive/test/elements.hpp>

#include <vsm/utility.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <optional>
#include <ranges>

namespace vsm::intrusive::test {

// Checks that a tree holds exactly the elements with values [base, base + count).
template<typename Tree>
void check_tree_contents(Tree& tree, int const base, int const count)
{
	auto const expected = std::views::iota(base, base + count);

	REQUIRE(tree.size() == static_cast<size_t>(count));
	REQUIRE(tree.empty() == (count == 0));
	REQUIRE(std::ranges::equal(values(tree), expected));
	REQUIRE(std::ranges::equal(values(tree) | std::views::reverse, expected | std::views::reverse));

	for (int const value : expected)
	{
		auto const it = tree.find(value);
		REQUIRE(it != tree.end());
		REQUIRE(it->value == value);
	}

	REQUIRE(tree.find(base + count) == tree.end());
}

// Checks that a tree which received its elements by a move or swap remains fully usable:
// erasing every element (including the root), inserting again, and flattening.
template<typename Tree>
void check_tree_usable(Tree& tree, unique_elements& e, int const base, int const count, int const new_base)
{
	check_tree_contents(tree, base, count);

	for (int i = 0; i < count; ++i)
	{
		tree.erase(e(base + i));
	}
	check_tree_contents(tree, 0, 0);
	REQUIRE(tree.begin() == tree.end());

	for (int i = 0; i < 5; ++i)
	{
		REQUIRE(tree.insert(e(new_base + i)).inserted);
	}
	check_tree_contents(tree, new_base, 5);

	auto list = tree.flatten();
	REQUIRE(std::ranges::equal(values(list), std::views::iota(new_base, new_base + 5)));
	check_tree_contents(tree, 0, 0);
}

template<typename Tree>
void check_tree_move_and_swap()
{
	enum class how { move_constructed, move_assigned, move_assigned_over_non_empty, swapped };

	how const h = GENERATE(
		how::move_constructed,
		how::move_assigned,
		how::move_assigned_over_non_empty,
		how::swapped);

	int const count = GENERATE(0, 1, 2, 10);
	CAPTURE(h, count);

	unique_elements e;

	auto const fill = [&](Tree& tree, int const base, int const n)
	{
		for (int i = 0; i < n; ++i)
		{
			REQUIRE(tree.insert(e(base + i)).inserted);
		}
	};

	Tree source;
	fill(source, 0, count);

	std::optional<Tree> target;
	switch (h)
	{
	case how::move_constructed:
		target.emplace(vsm_move(source));
		break;

	case how::move_assigned:
		target.emplace();
		*target = vsm_move(source);
		break;

	case how::move_assigned_over_non_empty:
		target.emplace();
		fill(*target, 100, 3);
		*target = vsm_move(source);
		break;

	case how::swapped:
		target.emplace();
		fill(*target, 100, 3);
		swap(*target, source);
		break;
	}

	check_tree_usable(*target, e, 0, count, 200);

	if (h == how::swapped)
	{
		check_tree_usable(source, e, 100, 3, 300);
	}
	else
	{
		check_tree_usable(source, e, 0, 0, 300);
	}
}

} // namespace vsm::intrusive::test
