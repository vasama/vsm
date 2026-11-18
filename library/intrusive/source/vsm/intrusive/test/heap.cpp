#include <vsm/intrusive/heap.hpp>

#include <vsm/intrusive/test/elements.hpp>

#include <catch2/catch_all.hpp>

#include <optional>
#include <random>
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

static_assert(std::is_nothrow_move_constructible_v<max_heap<element, key_selector>>);
static_assert(std::is_nothrow_move_assignable_v<max_heap<element, key_selector>>);

struct two_heaps
{
	std::vector<int> std_heap;
	max_heap<element, key_selector> vsm_heap;
	elements e;

	[[nodiscard]] bool empty() const
	{
		bool const empty = vsm_heap.empty();
		REQUIRE(empty == std_heap.empty());
		return empty;
	}

	void push(int const value)
	{
		vsm_heap.push(e(value));

		std_heap.push_back(value);
		std::ranges::push_heap(std_heap);
	}

	int pop()
	{
		int const vsm_value = vsm_heap.pop().value;

		std::ranges::pop_heap(std_heap);
		int const std_value = std_heap.back();
		std_heap.pop_back();

		REQUIRE(vsm_value == std_value);

		return vsm_value;
	}

	bool remove(int const value)
	{
		auto const std_it = std::ranges::find(std_heap, value);
		auto const vsm_it = std::find_if(
			e.list.begin(), e.list.end(),
			[&](auto const& x) { return x.value == value; });

		bool const std_found = std_it != std_heap.end();
		bool const vsm_found = vsm_it != e.list.end();

		REQUIRE(std_found == vsm_found);

		if (vsm_found)
		{
			std_heap.erase(std_it);
			std::ranges::make_heap(std_heap);
			vsm_heap.remove(*vsm_it);
		}

		return vsm_found;
	}
};

TEST_CASE("heap::push", "[intrusive][heap]")
{
	two_heaps heaps;

	heaps.push(2);
	heaps.push(1);
	heaps.push(3);

	CHECK(heaps.pop() == 3);
	CHECK(heaps.pop() == 2);
	CHECK(heaps.pop() == 1);

	CHECK(heaps.empty());
}

TEST_CASE("heap::remove", "[intrusive][heap]")
{
	two_heaps heaps;

	for (int i = 7; i > 0; --i)
	{
		heaps.push(i);
	}

	int const remove = GENERATE(1, 4, 7);
	CHECK(heaps.remove(remove));

	for (int i = 7; i > 0; --i)
	{
		if (i != remove)
		{
			CHECK(i == heaps.pop());
		}
	}

	CHECK(heaps.empty());
}

TEST_CASE("heap mass test", "[intrusive][heap]")
{
	std::vector<int> array;
	max_heap<element, key_selector> heap;
	elements e;

	auto&& rng = Catch::sharedRng();
	Catch::uniform_integer_distribution distribution(
		0,
		std::numeric_limits<int>::max());

	for (size_t i = 0; i < 10000; ++i)
	{
		int const value = distribution(rng);

		array.push_back(value);
		heap.push(e(value));
	}

	std::ranges::sort(array, std::greater{});

	for (int const value : array)
	{
		REQUIRE(!heap.empty());
		CHECK(value == heap.pop().value);
	}

	CHECK(heap.empty());
}

using heap_type = max_heap<element, key_selector>;

// Checks that a heap holds the elements with values [base, base + count), then that it remains
// usable: removes the root, pops the rest in order, and pushes new elements, which are left in
// the heap to be destroyed with it.
static void require_heap_usable(
	heap_type& heap,
	elements& e,
	int const base,
	int const count,
	int const new_base)
{
	REQUIRE(heap.size() == static_cast<size_t>(count));
	REQUIRE(heap.empty() == (count == 0));

	if (count != 0)
	{
		REQUIRE(heap.peek().value == base + count - 1);
		heap.remove(heap.peek());

		for (int i = count - 2; i >= 0; --i)
		{
			REQUIRE(heap.pop().value == base + i);
		}
	}
	REQUIRE(heap.empty());

	for (int i = 0; i < 5; ++i)
	{
		heap.push(e(new_base + i));
	}
	REQUIRE(heap.size() == 5);
	REQUIRE(heap.peek().value == new_base + 4);
}

TEST_CASE("heap can be moved and swapped", "[intrusive][heap]")
{
	enum class how { move_constructed, move_assigned, move_assigned_over_non_empty, swapped };

	how const h = GENERATE(
		how::move_constructed,
		how::move_assigned,
		how::move_assigned_over_non_empty,
		how::swapped);

	int const count = GENERATE(0, 1, 2, 10);
	CAPTURE(h, count);

	// Declared before the heaps, which are destroyed while they still hold elements.
	elements e;

	auto const fill = [&](heap_type& heap, int const base, int const n)
	{
		for (int i = 0; i < n; ++i)
		{
			heap.push(e(base + i));
		}
	};

	heap_type source;
	fill(source, 0, count);

	std::optional<heap_type> target;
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

	require_heap_usable(*target, e, 0, count, 200);

	if (h == how::swapped)
	{
		require_heap_usable(source, e, 100, 3, 300);
	}
	else
	{
		require_heap_usable(source, e, 0, 0, 300);
	}
}

} // namespace
