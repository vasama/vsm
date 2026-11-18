#include <vsm/intrusive/mpsc_queue.hpp>

#include <vsm/intrusive/test/elements.hpp>

#include <catch2/catch_all.hpp>

using namespace vsm;
using namespace vsm::intrusive;
using namespace vsm::intrusive::test;

namespace {

TEST_CASE("mpsc_queue", "[intrusive][mpsc_queue]")
{
	elements e;

	mpsc_queue<element> q;
	std::vector<int> v;

	for (int i = 0; i < 10; ++i)
	{
		// push_back returns true only if the queue was empty.
		REQUIRE(q.push_back(e(i)) == (i == 0));
		v.push_back(i);
	}

	forward_list<element> l;

	SECTION("pop_all")
	{
		l = q.pop_all();
	}

	SECTION("pop_all_reversed")
	{
		l = q.pop_all_reversed();
		std::ranges::reverse(v);
	}

	REQUIRE(std::ranges::equal(values(l), v));

	// The queue is empty again.
	REQUIRE(q.pop_all().empty());
	REQUIRE(q.push_back(e(10)));
}

TEST_CASE("mpsc_queue pop from an empty queue", "[intrusive][mpsc_queue]")
{
	elements e;

	mpsc_queue<element> q;
	bool const reversed = GENERATE(false, true);
	CAPTURE(reversed);

	forward_list<element> l = reversed ? q.pop_all_reversed() : q.pop_all();
	REQUIRE(l.empty());
	REQUIRE(l.begin() == l.end());

	// The list is usable.
	l.push_back(e(1));
	l.push_back(e(2));
	REQUIRE(std::ranges::equal(values(l), std::vector<int>{ 1, 2 }));
}

TEST_CASE("mpsc_queue::splice_back and splice_back_reversed", "[intrusive][mpsc_queue]")
{
	elements e;

	std::vector<int> const queue_values = GENERATE(std::vector<int>{}, std::vector<int>{ 0, 1 });
	std::vector<int> const list_values = GENERATE(std::vector<int>{}, std::vector<int>{ 10 }, std::vector<int>{ 10, 11, 12 });
	bool const reversed = GENERATE(false, true);
	CAPTURE(queue_values, list_values, reversed);

	mpsc_queue<element> q;
	for (int const value : queue_values)
	{
		q.push_back(e(value));
	}

	forward_list<element> l;
	for (int const value : list_values)
	{
		l.push_back(e(value));
	}

	bool const was_empty = reversed
		? q.splice_back_reversed(vsm_move(l))
		: q.splice_back(vsm_move(l));

	REQUIRE(was_empty == (queue_values.empty() && !list_values.empty()));
	REQUIRE(l.empty()); // NOLINT(bugprone-use-after-move)

	// Elements pushed after the splice come after the spliced elements.
	q.push_back(e(100));

	std::vector<int> expected = queue_values;
	if (reversed)
	{
		expected.insert(expected.end(), list_values.rbegin(), list_values.rend());
	}
	else
	{
		expected.insert(expected.end(), list_values.begin(), list_values.end());
	}
	expected.push_back(100);

	REQUIRE(std::ranges::equal(values(q.pop_all()), expected));

	// The source list remains usable.
	l.push_back(e(200));
	l.push_back(e(201));
	REQUIRE(std::ranges::equal(values(l), std::vector<int>{ 200, 201 }));
}

} // namespace
