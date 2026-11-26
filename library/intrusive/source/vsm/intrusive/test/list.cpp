#include <vsm/intrusive/list.hpp>

#include <vsm/intrusive/test/elements.hpp>

#include <catch2/catch_all.hpp>

#include <ranges>
#include <type_traits>
#include <vector>

using namespace vsm;
using namespace vsm::intrusive;
using namespace vsm::intrusive::test;

namespace {

using list_type = vsm::intrusive::list<element>;

static_assert(std::bidirectional_iterator<list_type::iterator>);
static_assert(std::bidirectional_iterator<list_type::const_iterator>);
static_assert(std::ranges::bidirectional_range<list_type>);
static_assert(std::is_nothrow_move_constructible_v<list_type>);
static_assert(std::is_nothrow_move_assignable_v<list_type>);

static bool check_values(list_type const& list, std::initializer_list<int> const values)
{
	return std::ranges::equal(
		list | std::views::transform([](element const& e) { return e.value; }),
		values);
}

// Checks the size and the order of the elements in both directions.
static void require_values(list_type const& list, std::vector<int> const& values)
{
	REQUIRE(list.size() == values.size());
	REQUIRE(list.empty() == values.empty());
	REQUIRE(std::ranges::equal(test::values(list), values));
	REQUIRE(std::ranges::equal(test::values(list) | std::views::reverse, values | std::views::reverse));
}

static list_type make_list(elements& e, std::vector<int> const& values)
{
	list_type list;
	for (int const value : values)
	{
		list.push_back(e(value));
	}
	return list;
}

TEST_CASE("list::push_back", "[intrusive][list]")
{
	list_type list;
	elements e;

	list.push_back(e(1));
	CHECK(list.size() == 1);
	CHECK(list.front().value == 1);
	CHECK(list.back().value == 1);

	list.push_back(e(2));
	CHECK(list.size() == 2);
	CHECK(list.front().value == 1);
	CHECK(list.back().value == 2);

	list.push_back(e(3));
	CHECK(list.size() == 3);
	CHECK(list.front().value == 1);
	CHECK(list.back().value == 3);
}

TEST_CASE("list::push_front", "[intrusive][list]")
{
	list_type list;
	elements e;

	list.push_front(e(1));
	CHECK(list.size() == 1);
	CHECK(list.front().value == 1);
	CHECK(list.back().value == 1);

	list.push_front(e(2));
	CHECK(list.size() == 2);
	CHECK(list.front().value == 2);
	CHECK(list.back().value == 1);

	list.push_front(e(3));
	CHECK(list.size() == 3);
	CHECK(list.front().value == 3);
	CHECK(list.back().value == 1);
}

TEST_CASE("list::insert_before and insert_after", "[intrusive][list]")
{
	list_type list;
	elements e;

	auto& e1 = e(1);
	list.push_back(e1);

	auto& e3 = e(3);
	list.push_back(e3);

	SECTION("insert_before e3")
	{
		list.insert_before(e3, e(2));
	}

	SECTION("insert_before e3 iterator")
	{
		list.insert_before(list.make_iterator(e3), e(2));
	}

	SECTION("insert_after e1")
	{
		list.insert_after(e1, e(2));
	}

	SECTION("insert_after e1 iterator")
	{
		list.insert_after(list.make_iterator(e1), e(2));
	}

	CHECK(check_values(list, { 1, 2, 3 }));
}

TEST_CASE("list iteration.", "[intrusive][list]")
{
	list_type list;
	elements e;

	int const count = GENERATE(0, 100);

	for (int i = 0; i < count; ++i)
	{
		list.push_back(e(i));
	}

	auto beg = std::ranges::begin(list);
	auto const end = std::ranges::end(list);

	for (int i = 0; i < count; ++i, ++beg)
	{
		REQUIRE(beg != end);
		CHECK(beg->value == i);
	}

	CHECK(beg == end);
}

TEST_CASE("list can be move constructed", "[intrusive][list]")
{
	elements e;

	list_type empty;
	list_type moved_empty(vsm_move(empty));
	CHECK(moved_empty.empty());
	CHECK(empty.empty());

	list_type source;
	source.push_back(e(1));
	source.push_back(e(2));
	source.push_back(e(3));

	list_type list(vsm_move(source));
	CHECK(check_values(list, { 1, 2, 3 }));
	CHECK(list.size() == 3);
	CHECK(source.empty());

	// Both lists remain usable.
	list.push_back(e(4));

	// NOLINTNEXTLINE(clang-analyzer-cplusplus.Move)
	source.push_back(e(5));
	CHECK(check_values(list, { 1, 2, 3, 4 }));
	CHECK(check_values(source, { 5 }));
}

TEST_CASE("list::remove", "[intrusive][list]")
{
	list_type list;
	elements e;

	element* elements[5];
	for (int i = 0; i < 5; ++i)
	{
		element& new_element = e(i);
		list.push_back(new_element);
		elements[static_cast<size_t>(i)] = &new_element;
	}

	int const remove = GENERATE(0, 2, 4);
	list.remove(*elements[remove]);

	int expected[4];
	for (int i = 0, j = 0; i < 5; ++i)
	{
		if (i != remove)
		{
			expected[j++] = i;
		}
	}

	CHECK(std::ranges::equal(expected, test::values(list)));
}

TEST_CASE("list::remove during iteration.", "[intrusive][list]")
{
	list_type list;
	elements e;

	list.push_back(e(1));
	list.push_back(e(2));
	list.push_back(e(3));

	auto beg = std::ranges::begin(list);
	auto const end = std::ranges::end(list);

	REQUIRE(beg != end);
	CHECK(beg->value == 1);
	{
		auto const next = std::next(beg);
		REQUIRE(next != end);
		CHECK(next->value == 2);
		list.remove(*next);
	}
	REQUIRE(beg != end);
	CHECK(beg->value == 1);
	{
		auto const next = std::next(beg);
		REQUIRE(next != end);
		CHECK(next->value == 3);
		list.remove(*next);
	}
	REQUIRE(beg != end);
	CHECK(beg->value == 1);

	CHECK(++beg == end);
}

TEST_CASE("list element with private link", "[intrusive][list]")
{
	class private_element : list_link
	{
		friend vsm::intrusive::access;
	};

	private_element e;
	vsm::intrusive::list<private_element> list;
	list.push_back(e);
}

TEST_CASE("list can be move assigned", "[intrusive][list]")
{
	elements e;

	std::vector<int> const target_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10, 11 });
	std::vector<int> const source_values = GENERATE(std::vector<int>{}, std::vector<int>{ 1 }, std::vector<int>{ 1, 2, 3 });
	CAPTURE(target_values, source_values);

	list_type target = make_list(e, target_values);
	list_type source = make_list(e, source_values);

	target = vsm_move(source);
	require_values(target, source_values);
	require_values(source, {});

	// Both lists remain usable.
	target.push_back(e(4));
	source.push_back(e(5));

	std::vector<int> expected = source_values;
	expected.push_back(4);
	require_values(target, expected);
	require_values(source, { 5 });
}

TEST_CASE("list::splice_front and splice_back", "[intrusive][list]")
{
	elements e;

	std::vector<int> const values = GENERATE(std::vector<int>{}, std::vector<int>{ 1 }, std::vector<int>{ 1, 2 });
	std::vector<int> const other_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10 }, std::vector<int>{ 10, 11, 12 });
	bool const front = GENERATE(false, true);
	CAPTURE(values, other_values, front);

	list_type list = make_list(e, values);
	list_type other = make_list(e, other_values);

	std::vector<int> expected;
	if (front)
	{
		list.splice_front(vsm_move(other));
		expected = other_values;
		expected.insert(expected.end(), values.begin(), values.end());
	}
	else
	{
		list.splice_back(vsm_move(other));
		expected = values;
		expected.insert(expected.end(), other_values.begin(), other_values.end());
	}

	require_values(list, expected);
	require_values(other, {});

	// Both lists remain usable.
	list.push_front(e(0));
	list.push_back(e(100));
	other.push_back(e(50));

	expected.insert(expected.begin(), 0);
	expected.push_back(100);
	require_values(list, expected);
	require_values(other, { 50 });
}

TEST_CASE("list::make_iterator", "[intrusive][list]")
{
	elements e;
	std::vector<element*> elements;

	list_type list;
	for (int i = 0; i < 5; ++i)
	{
		elements.push_back(&e(i));
		list.push_back(*elements.back());
	}

	list_type const& const_list = list;

	for (int i = 0; i < 5; ++i)
	{
		CAPTURE(i);

		auto const it = list.make_iterator(*elements[static_cast<size_t>(i)]);
		REQUIRE(&*it == elements[static_cast<size_t>(i)]);
		REQUIRE(std::distance(it, list.end()) == 5 - i);

		auto const const_it = const_list.make_iterator(*elements[static_cast<size_t>(i)]);
		REQUIRE(&*const_it == elements[static_cast<size_t>(i)]);
		REQUIRE(std::distance(const_it, const_list.end()) == 5 - i);
	}
}

TEST_CASE("list::splice_before and splice_after", "[intrusive][list]")
{
	elements e;

	std::vector<int> const values = { 1, 2, 3 };
	std::vector<int> const other_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10 }, std::vector<int>{ 10, 11 });

	// The index in values at which the other values are spliced in.
	int const index = GENERATE(0, 1, 2, 3);
	bool const after = GENERATE(false, true);
	bool const by_iterator = GENERATE(false, true);
	CAPTURE(other_values, index, after, by_iterator);

	list_type list = make_list(e, values);
	list_type other = make_list(e, other_values);

	if (after)
	{
		// Splice after the element before index, or before_begin.
		if (by_iterator)
		{
			list.splice_after(std::next(list.before_begin(), index), vsm_move(other));
		}
		else if (index != 0)
		{
			list.splice_after(*std::next(list.begin(), index - 1), vsm_move(other));
		}
		else
		{
			return;
		}
	}
	else
	{
		// Splice before the element at index, or end.
		if (by_iterator)
		{
			list.splice_before(std::next(list.begin(), index), vsm_move(other));
		}
		else if (index != 3)
		{
			list.splice_before(*std::next(list.begin(), index), vsm_move(other));
		}
		else
		{
			return;
		}
	}

	std::vector<int> expected(values.begin(), values.begin() + index);
	expected.insert(expected.end(), other_values.begin(), other_values.end());
	expected.insert(expected.end(), values.begin() + index, values.end());

	require_values(list, expected);
	require_values(other, {});

	// Both lists remain usable.
	list.push_back(e(100));
	other.push_back(e(50));

	expected.push_back(100);
	require_values(list, expected);
	require_values(other, { 50 });
}

} // namespace
