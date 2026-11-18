#pragma once

#include <vsm/intrusive/test/elements.hpp>

#include <vsm/utility.hpp>

#include <catch2/catch_all.hpp>

#include <algorithm>
#include <optional>
#include <ranges>
#include <set>
#include <vector>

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

	Tree const& const_tree = tree;

	for (int const value : expected)
	{
		auto const it = tree.find(value);
		REQUIRE(it != tree.end());
		REQUIRE(it->value == value);

		auto const const_it = const_tree.find(value);
		REQUIRE(const_it != const_tree.end());
		REQUIRE(&*const_it == &*it);
	}

	REQUIRE(tree.find(base + count) == tree.end());
	REQUIRE(const_tree.find(base + count) == const_tree.end());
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

// Checks lower_bound and upper_bound against std::set, for keys of, between, below and above the
// elements, through both const and non-const overloads and with a key of a different type.
template<typename Tree>
void check_tree_bounds()
{
	int const count = GENERATE(0, 1, 2, 3, 7, 20);
	CAPTURE(count);

	elements e;
	Tree tree;
	std::set<int> std_tree;

	for (int i = 0; i < count; ++i)
	{
		REQUIRE(tree.insert(e(i * 10)).inserted);
		std_tree.insert(i * 10);
	}

	Tree const& const_tree = tree;

	for (int key = -5; key <= count * 10 + 5; key += 5)
	{
		CAPTURE(key);

		auto const check = [&](auto const std_it, auto const& t, auto const it)
		{
			if (std_it == std_tree.end())
			{
				REQUIRE(it == t.end());
			}
			else
			{
				REQUIRE(it != t.end());
				REQUIRE(it->value == *std_it);
			}
		};

		auto const std_lower = std_tree.lower_bound(key);
		check(std_lower, tree, tree.lower_bound(key));
		check(std_lower, const_tree, const_tree.lower_bound(key));
		check(std_lower, tree, tree.lower_bound(static_cast<long>(key)));

		auto const std_upper = std_tree.upper_bound(key);
		check(std_upper, tree, tree.upper_bound(key));
		check(std_upper, const_tree, const_tree.upper_bound(key));
		check(std_upper, tree, tree.upper_bound(static_cast<long>(key)));
	}
}

// Checks that make_iterator, const and non-const, refers to the element and iterates from it.
template<typename Tree>
void check_tree_make_iterator()
{
	int const count = GENERATE(1, 2, 3, 7, 20);
	CAPTURE(count);

	elements e;
	Tree tree;

	std::vector<element*> elements;
	for (int i = 0; i < count; ++i)
	{
		elements.push_back(&e(i));
		REQUIRE(tree.insert(*elements.back()).inserted);
	}

	Tree const& const_tree = tree;

	for (int i = 0; i < count; ++i)
	{
		CAPTURE(i);

		auto const it = tree.make_iterator(*elements[static_cast<size_t>(i)]);
		REQUIRE(&*it == elements[static_cast<size_t>(i)]);
		REQUIRE(it == tree.find(i));
		REQUIRE(std::distance(it, tree.end()) == count - i);

		auto const const_it = const_tree.make_iterator(*elements[static_cast<size_t>(i)]);
		REQUIRE(&*const_it == elements[static_cast<size_t>(i)]);
		REQUIRE(const_it == const_tree.find(i));
		REQUIRE(std::distance(const_it, const_tree.end()) == count - i);
	}
}

// Replaces each element in turn by an equivalent one, through both overloads, then checks that the
// replacements are fully part of the tree.
template<typename Tree>
void check_tree_replace()
{
	elements e;

	int const count = GENERATE(1, 2, 3, 7, 20);
	bool const by_iterator = GENERATE(false, true);
	CAPTURE(count, by_iterator);

	Tree tree;
	for (int i = 0; i < count; ++i)
	{
		REQUIRE(tree.insert(e(i)).inserted);
	}

	// Replace each element in turn: leaves, inner elements and the root.
	for (int i = 0; i < count; ++i)
	{
		CAPTURE(i);

		element& existing = *tree.find(i);
		element& replacement = e(i);

		if (by_iterator)
		{
			tree.replace(tree.make_iterator(existing), replacement);
		}
		else
		{
			tree.replace(existing, replacement);
		}

		REQUIRE(&*tree.find(i) == &replacement);
		REQUIRE(tree.size() == static_cast<size_t>(count));
		REQUIRE(std::ranges::equal(values(tree), std::views::iota(0, count)));
		REQUIRE(std::ranges::equal(
			values(tree) | std::views::reverse,
			std::views::iota(0, count) | std::views::reverse));
	}

	// The replacements are fully part of the tree, including its balancing information:
	// insert more elements and erase all of them in a scrambled order, which rebalances the tree.
	int const total = count + 50;
	for (int i = count; i < total; ++i)
	{
		REQUIRE(tree.insert(e(i)).inserted);
	}

	std::set<int> remaining;
	for (int i = 0; i < total; ++i)
	{
		remaining.insert(i);
	}

	for (int i = 0; i < total; ++i)
	{
		int const value = i * 37 % total;
		if (remaining.erase(value) == 0)
		{
			continue;
		}

		tree.erase(*tree.find(value));
		REQUIRE(tree.size() == remaining.size());
		REQUIRE(std::ranges::equal(values(tree), remaining));
	}

	for (int const value : std::vector<int>(remaining.begin(), remaining.end()))
	{
		tree.erase(*tree.find(value));
		remaining.erase(value);
		REQUIRE(std::ranges::equal(values(tree), remaining));
	}
	REQUIRE(tree.empty());
}

} // namespace vsm::intrusive::test
