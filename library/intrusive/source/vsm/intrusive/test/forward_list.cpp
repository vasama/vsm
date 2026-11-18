#include <vsm/intrusive/forward_list.hpp>

#include <vsm/intrusive/test/elements.hpp>

#include <vsm/utility.hpp>

#include <catch2/catch_all.hpp>

#include <vector>

using namespace vsm;
using namespace vsm::intrusive;
using namespace vsm::intrusive::test;

vsm_clang_diagnostic(ignored "-Wself-move")

namespace {

using list_type = vsm::intrusive::forward_list<element>;

static_assert(std::forward_iterator<list_type::iterator>);
static_assert(std::forward_iterator<list_type::const_iterator>);
static_assert(std::ranges::forward_range<list_type>);

static void check_content(list_type const& l, std::vector<int> const& expect)
{
	CHECK(l.empty() == expect.empty());

	auto it = l.begin();
	auto const end = l.end();

	for (int const e : expect)
	{
		REQUIRE(it != end);
		CHECK(it++->value == e);
	}
	REQUIRE(it == end);

	if (!expect.empty())
	{
		CHECK(l.front().value == expect.front());
	}
}

static list_type make_list(elements& e, std::vector<int> const& values)
{
	list_type l;
	for (int const value : values)
	{
		l.push_back(e(value));
	}
	return l;
}

// Checks that a list with the specified contents remains fully usable: pushing at both ends relies
// on the tail being correct.
static void check_usable(list_type& l, elements& e, std::vector<int> expect)
{
	check_content(l, expect);

	l.push_back(e(100));
	l.push_front(e(-100));
	expect.push_back(100);
	expect.insert(expect.begin(), -100);
	check_content(l, expect);
}

TEST_CASE("forward_list::push_front", "[intrusive][forward_list]")
{
	list_type l;
	elements e;

	l.push_front(e(1));
	check_content(l, { 1 });
	CHECK(l.front().value == 1);

	l.push_front(e(2));
	check_content(l, { 2, 1 });
	CHECK(l.front().value == 2);

	l.push_front(e(3));
	check_content(l, { 3, 2, 1 });
	CHECK(l.front().value == 3);
}

TEST_CASE("forward_list::push_back", "[intrusive][forward_list]")
{
	list_type l;
	elements e;

	l.push_back(e(1));
	check_content(l, { 1 });
	CHECK(l.front().value == 1);

	l.push_back(e(2));
	check_content(l, { 1, 2 });
	CHECK(l.front().value == 1);

	l.push_back(e(3));
	check_content(l, { 1, 2, 3 });
	CHECK(l.front().value == 1);
}

TEST_CASE("forward_list::pop_front", "[intrusive][forward_list]")
{
	list_type l;
	elements e;

	l.push_front(e(1));
	l.push_front(e(2));
	l.push_front(e(3));

	CHECK(l.pop_front().value == 3);
	check_content(l, { 2, 1 });
	CHECK(l.front().value == 2);

	CHECK(l.pop_front().value == 2);
	check_content(l, { 1 });
	CHECK(l.front().value == 1);

	CHECK(l.pop_front().value == 1);
	check_content(l, {});

	// Popping the last element resets the tail.
	check_usable(l, e, {});
}

TEST_CASE("forward_list::splice_front and splice_back", "[intrusive][forward_list]")
{
	elements e;

	std::vector<int> const values = GENERATE(std::vector<int>{}, std::vector<int>{ 1 }, std::vector<int>{ 1, 2 });
	std::vector<int> const other_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10 }, std::vector<int>{ 10, 11, 12 });
	bool const front = GENERATE(false, true);
	CAPTURE(values, other_values, front);

	list_type l = make_list(e, values);
	list_type other = make_list(e, other_values);

	std::vector<int> expected;
	if (front)
	{
		l.splice_front(vsm_move(other));
		expected = other_values;
		expected.insert(expected.end(), values.begin(), values.end());
	}
	else
	{
		l.splice_back(vsm_move(other));
		expected = values;
		expected.insert(expected.end(), other_values.begin(), other_values.end());
	}

	check_usable(l, e, expected);
	check_usable(other, e, {});
}

TEST_CASE("forward_list::clear", "[intrusive][forward_list]")
{
	elements e;

	std::vector<int> const values = GENERATE(std::vector<int>{}, std::vector<int>{ 1 }, std::vector<int>{ 1, 2, 3 });
	CAPTURE(values);

	list_type l = make_list(e, values);
	l.clear();
	check_usable(l, e, {});
}

TEST_CASE("forward_list constructed from a null head and tail", "[intrusive][forward_list]")
{
	elements e;

	list_type l(nullptr, nullptr);
	check_usable(l, e, {});
}

TEST_CASE("forward_list can be moved and swapped", "[intrusive][forward_list]")
{
	enum class how { move_constructed, move_assigned, swapped };

	elements e;

	how const h = GENERATE(how::move_constructed, how::move_assigned, how::swapped);
	std::vector<int> const values = GENERATE(std::vector<int>{}, std::vector<int>{ 1 }, std::vector<int>{ 1, 2, 3 });
	std::vector<int> const target_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10, 11 });
	CAPTURE(h, values, target_values);

	list_type source = make_list(e, values);

	switch (h)
	{
	case how::move_constructed:
		{
			list_type target(vsm_move(source));
			check_usable(target, e, values);
			check_usable(source, e, {}); // NOLINT(bugprone-use-after-move)
		}
		break;

	case how::move_assigned:
		{
			list_type target = make_list(e, target_values);
			target = vsm_move(source);
			check_usable(target, e, values);
			check_usable(source, e, {}); // NOLINT(bugprone-use-after-move)
		}
		break;

	case how::swapped:
		{
			list_type target = make_list(e, target_values);
			swap(target, source);
			check_usable(target, e, values);
			check_usable(source, e, target_values);
		}
		break;
	}
}

TEST_CASE("forward_list move constructor", "[intrusive][forward_list]")
{
	elements e;

	list_type l1;
	l1.push_back(e(1));

	list_type l2 = std::move(l1);

	REQUIRE(l1.empty()); // NOLINT(bugprone-use-after-move)
	REQUIRE(l2.pop_front().value == 1);
}

TEST_CASE("forward_list move assignment", "[intrusive][forward_list]")
{
	elements e;

	list_type l1;
	l1.push_back(e(1));

	list_type l2;
	l2 = std::move(l1);

	REQUIRE(l1.empty()); // NOLINT(bugprone-use-after-move)
	REQUIRE(l2.pop_front().value == 1);
}

TEST_CASE("forward_list self assignment", "[intrusive][forward_list]")
{
	elements e;

	list_type l1;
	l1.push_back(e(1));

	l1 = vsm_move(l1);

	check_usable(l1, e, { 1 });
}

} // namespace
