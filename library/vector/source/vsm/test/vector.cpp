#include <vsm/vector.hpp>

#include <vsm/testing/allocator.hpp>
#include <vsm/testing/instance_counter.hpp>

#include <catch2/catch_all.hpp>

#include <cstdint>
#include <exception>
#include <new>
#include <ranges>
#include <stdexcept>
#include <vector>

using namespace vsm;

namespace {

struct trivial
{
	size_t value;

	trivial() = default;

	trivial(size_t value)
		: value(value)
	{
	}
};

struct non_trivial : test::counted
{
	size_t value;

	non_trivial()
		: value(0)
	{
	}

	non_trivial(size_t value)
		: value(value)
	{
	}

	non_trivial(non_trivial&& other) noexcept
		: value(other.value)
	{
		other.value = 0;
	}

	non_trivial& operator=(non_trivial&& other) noexcept
	{
		value = other.value;
		other.value = 0;
		return *this;
	}

	~non_trivial()
	{
		[[maybe_unused]] auto const volatile v = value;
	}
};

template<typename Range>
static auto values(Range const& range)
{
	using type = std::ranges::range_value_t<Range>;
	return range | std::views::transform(&type::value);
}

template<typename T, size_t Capacity>
using test_vector = small_vector<T, Capacity>;

template<typename Vector>
inline constexpr size_t local_capacity_v = 0;

template<typename T, size_t Capacity, typename Allocator>
inline constexpr size_t local_capacity_v<small_vector<T, Capacity, Allocator>> = Capacity;

// True if the elements of the vector are stored within the vector object itself.
template<typename Vector>
static bool is_local(Vector const& vec)
{
	auto const data = reinterpret_cast<std::uintptr_t>(vec.data());
	auto const self = reinterpret_cast<std::uintptr_t>(&vec);
	return data >= self && data < self + sizeof(vec);
}

// True if a vector of this type holding size elements is expected to use its local storage.
template<typename Vector>
static bool expect_local(size_t const size)
{
	return local_capacity_v<Vector> != 0 && size <= local_capacity_v<Vector>;
}

// Fills a vector with size elements with the values [base, base + size).
template<typename Vector>
static void fill(Vector& vec, size_t const size, size_t const base)
{
	vec.resize(size);
	for (size_t i = 0; i < size; ++i)
	{
		vec[i].value = base + i;
	}
	REQUIRE(is_local(vec) == expect_local<Vector>(size));
}

// Checks that a vector holds the values [base, base + size) in the expected storage, and remains
// usable.
template<typename Vector>
static void check_moved(Vector& vec, size_t const size, size_t const base)
{
	REQUIRE(vec.size() == size);
	REQUIRE(is_local(vec) == expect_local<Vector>(size));
	REQUIRE(std::ranges::equal(values(vec), std::views::iota(base, base + size)));

	vec.push_back(base + size);
	REQUIRE(std::ranges::equal(values(vec), std::views::iota(base, base + size + 1)));
}

using vector_types = std::tuple
<
	test_vector<trivial, 0>,
	test_vector<trivial, 20>,
	test_vector<non_trivial, 0>,
	test_vector<non_trivial, 20>
>;

} // namespace

TEMPLATE_LIST_TEST_CASE("vector can be default constructed", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;

	TestType vec;
	REQUIRE(vec.size() == 0);

	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be grown by emplacing back single elements",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		for (size_t i = 0; i < 100; ++i)
		{
			vec.emplace_back(i);
			REQUIRE(vec.size() == i + 1);
			REQUIRE(vec[i].value == i);
		}

		for (size_t i = 1; i < 100; ++i)
		{
			REQUIRE(vec[i].value == i);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be grown by emplacing single elements at the back",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		for (size_t i = 0; i < 100; ++i)
		{
			vec.emplace(vec.end(), i);
			REQUIRE(vec.size() == i + 1);
			REQUIRE(vec.back().value == i);
		}

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec[i].value == i);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be grown by emplacing single elements in the middle",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;
		std::vector<size_t> std_vec;

		for (size_t i = 0; i < 100; ++i)
		{
			size_t const j = vec.size() / 2;

			vec.emplace(vec.begin() + j, i);
			std_vec.insert(std_vec.begin() + static_cast<ptrdiff_t>(j), i);

			REQUIRE(vec.size() == i + 1);
			REQUIRE(vec[j].value == i);
		}

		REQUIRE(std::ranges::equal(values(vec), std_vec));
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be grown by emplacing single elements at the front",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		for (size_t i = 0; i < 100; ++i)
		{
			vec.emplace(vec.begin(), i);
			REQUIRE(vec.size() == i + 1);
			REQUIRE(vec.front().value == i);
		}

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec[i].value == 100 - i - 1);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be grown by resizing", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		vec.resize(1);
		REQUIRE(vec.size() == 1);
		REQUIRE(vec.front().value == 0);

		vec.front().value = 42;

		vec.resize(100);
		REQUIRE(vec.size() == 100);
		REQUIRE(vec.back().value == 0);

		REQUIRE(vec.front().value == 42);
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector growing by resizing within its capacity does not reallocate",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;
		vec.reserve(10);

		size_t const capacity = vec.capacity();
		auto const* const data = vec.data();

		vec.resize(1);
		vec.front().value = 42;

		vec.resize(capacity);
		REQUIRE(vec.size() == capacity);
		REQUIRE(vec.capacity() == capacity);
		REQUIRE(vec.data() == data);
		REQUIRE(vec.front().value == 42);
		REQUIRE(vec.back().value == 0);
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be shrunk by resizing", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		vec.resize(100);
		vec.front().value = 42;

		vec.resize(1);
		REQUIRE(vec.size() == 1);
		REQUIRE(vec.front().value == 42);
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector resizing can be a no-op", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		vec.resize(100);
		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
		}

		vec.resize(100);
		REQUIRE(vec.size() == 100);

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec[i].value == i);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be shrunk by popping back single elements",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		bool const use_pop_back_value = GENERATE(0, 1);

		TestType vec;

		vec.resize(100);
		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
		}

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec.back().value == 100 - i - 1);

			if (use_pop_back_value)
			{
				vec.pop_back();
			}
			else
			{
				REQUIRE(vec.pop_back_value().value == 100 - i - 1);
			}

			REQUIRE(vec.size() == 100 - i - 1);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be shrunk by erasing single elements at the front",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		vec.resize(100);
		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
		}

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec.front().value == i);
			vec.erase(vec.begin());
			REQUIRE(vec.size() == 100 - i - 1);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be shrunk by erasing single elements in the middle",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;
		std::vector<size_t> std_vec;

		vec.resize(100);
		std_vec.resize(100);

		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
			std_vec[i] = i;
		}

		for (size_t i = 0; i < 100; ++i)
		{
			size_t const j = vec.size() / 2;

			REQUIRE(vec[j].value == std_vec[j]);
			vec.erase(vec.begin() + j);
			std_vec.erase(std_vec.begin() + static_cast<ptrdiff_t>(j));
			REQUIRE(vec.size() == 100 - i - 1);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE(
	"vector can be shrunk by erasing single elements at the back",
	"[container][vector]",
	vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		vec.resize(100);
		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
		}

		for (size_t i = 0; i < 100; ++i)
		{
			REQUIRE(vec.back().value == 100 - i - 1);
			vec.erase(vec.end() - 1);
			REQUIRE(vec.size() == 100 - i - 1);
		}
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be cleared", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;

	TestType vec;
	vec.resize(GENERATE(as<size_t>(), 0, 1, 100));
	vec.clear();

	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be shrunk to fit", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		TestType vec;

		size_t const default_capacity = vec.capacity();

		vec.resize(1000);
		for (size_t i = 0; i < 100; ++i)
		{
			vec[i].value = i;
		}

		size_t const new_size = GENERATE(as<size_t>(), 0, 1, 100);

		vec.resize(new_size);
		vec.shrink_to_fit();

		REQUIRE(vec.size() == new_size);
		for (size_t i = 0; i < vec.size(); ++i)
		{
			REQUIRE(vec[i].value == i);
		}

		REQUIRE(vec.capacity() == std::max(new_size, default_capacity));

		// The vector is in the same state as one which never held elements.
		REQUIRE(is_local(vec) == expect_local<TestType>(new_size));
		if (vec.capacity() == 0)
		{
			REQUIRE(vec.data() == nullptr);
		}

		vec.push_back(new_size);
		REQUIRE(vec.size() == new_size + 1);
		REQUIRE(vec[new_size].value == new_size);
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be move constructed", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		size_t const size = GENERATE(as<size_t>(), 0, 1, 5, 20, 21, 100);
		CAPTURE(size);

		TestType vec_1;
		fill(vec_1, size, 0);

		TestType vec_2 = vsm_move(vec_1);

		check_moved(vec_2, size, 0);
		check_moved(vec_1, 0, 0); // NOLINT(clang-analyzer-cplusplus.Move)
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("vector can be move assigned", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		size_t const size_1 = GENERATE(as<size_t>(), 0, 1, 5, 20, 21, 100);
		size_t const size_2 = GENERATE(as<size_t>(), 0, 3, 100);
		CAPTURE(size_1, size_2);

		TestType vec_1;
		TestType vec_2;
		fill(vec_1, size_1, 0);
		fill(vec_2, size_2, 1000);

		vec_2 = vsm_move(vec_1);

		check_moved(vec_2, size_1, 0);
		check_moved(vec_1, 0, 0); // NOLINT(clang-analyzer-cplusplus.Move)
	}
	REQUIRE(instance_count.empty());
}

TEMPLATE_LIST_TEST_CASE("two vectors can be swapped", "[container][vector]", vector_types)
{
	test::scoped_count const instance_count;
	{
		size_t const size_1 = GENERATE(as<size_t>(), 0, 1, 5, 20, 21, 100);
		size_t const size_2 = GENERATE(as<size_t>(), 0, 3, 20, 100);
		CAPTURE(size_1, size_2);

		TestType vec_1;
		TestType vec_2;
		fill(vec_1, size_1, 0);
		fill(vec_2, size_2, 1000);

		vec_1.swap(vec_2);

		check_moved(vec_1, size_2, 1000);
		check_moved(vec_2, size_1, 0);
	}
	REQUIRE(instance_count.empty());
}

namespace {

// When not SIZE_MAX, the number of element constructions (other than moves) that succeed before
// one throws.
size_t g_constructions_until_throw = std::numeric_limits<size_t>::max();

// When not SIZE_MAX, the number of allocations that succeed before one fails.
size_t g_allocations_until_failure = std::numeric_limits<size_t>::max();

struct failure_scope
{
	failure_scope(size_t const constructions, size_t const allocations)
	{
		g_constructions_until_throw = constructions;
		g_allocations_until_failure = allocations;
	}

	failure_scope(failure_scope const&) = delete;
	failure_scope& operator=(failure_scope const&) = delete;

	~failure_scope()
	{
		g_constructions_until_throw = std::numeric_limits<size_t>::max();
		g_allocations_until_failure = std::numeric_limits<size_t>::max();
	}
};

// Decrements a countdown and returns true when it reaches zero. SIZE_MAX disables the countdown.
bool count_down(size_t& countdown)
{
	if (countdown == std::numeric_limits<size_t>::max())
	{
		return false;
	}

	return countdown-- == 0;
}

struct failing_allocator
{
	static constexpr bool is_propagatable = true;

	[[nodiscard]] allocation allocate(size_t const min_size, size_t const max_size) const noexcept
	{
		if (count_down(g_allocations_until_failure))
		{
			return allocation(nullptr);
		}
		return new_allocator().allocate(min_size, max_size);
	}

	void deallocate(allocation const allocation) const noexcept
	{
		new_allocator().deallocate(allocation);
	}
};

// Every constructor other than the move constructor may throw.
struct throwing_element : test::counted
{
	size_t value;

	throwing_element()
		: value(0)
	{
		maybe_throw();
	}

	throwing_element(size_t const value)
		: value(value)
	{
		maybe_throw();
	}

	throwing_element(throwing_element const& other)
		: test::counted(other)
		, value(other.value)
	{
		maybe_throw();
	}

	throwing_element(throwing_element&& other) noexcept
		: test::counted(other)
		, value(other.value)
	{
	}

	throwing_element& operator=(throwing_element const&) = default;
	throwing_element& operator=(throwing_element&&) = default;

	~throwing_element()
	{
		value = std::numeric_limits<size_t>::max();
	}

private:
	static void maybe_throw()
	{
		if (count_down(g_constructions_until_throw))
		{
			throw std::runtime_error("construction");
		}
	}
};

// A single pass input iterator with a separate sentinel type, so that its ranges are neither
// sized nor forward ranges.
struct input_only_iterator
{
	using value_type = size_t;
	using difference_type = ptrdiff_t;

	size_t const* m_ptr;

	size_t operator*() const
	{
		return *m_ptr;
	}

	input_only_iterator& operator++()
	{
		++m_ptr;
		return *this;
	}

	void operator++(int)
	{
		++m_ptr;
	}
};

struct input_only_sentinel
{
	size_t const* m_end;

	friend bool operator==(input_only_iterator const& it, input_only_sentinel const& sentinel)
	{
		return it.m_ptr == sentinel.m_end;
	}
};

static_assert(std::input_iterator<input_only_iterator>);
static_assert(!std::forward_iterator<input_only_iterator>);
static_assert(!std::sized_sentinel_for<input_only_sentinel, input_only_iterator>);

enum class growing_operation
{
	emplace_back,
	push_back_copy,
	emplace,
	push_back_n,
	push_back_default,
	append_range,
	append_input_range,
	insert_count,
	insert_default,
	insert_range,
	insert_input_range,
	resize,
	resize_default,
	resize_value,
};

// Applies an operation adding three elements (one for the single element operations) to both a
// vector and a model of its values.
template<typename Vector>
void apply(growing_operation const operation, Vector& vec, std::vector<size_t>& model)
{
	size_t const index = vec.size() / 2;
	std::vector<size_t> const range = { 200, 201, 202 };

	switch (operation)
	{
	case growing_operation::emplace_back:
		vec.emplace_back(size_t{ 100 });
		model.push_back(100);
		break;

	case growing_operation::push_back_copy:
		{
			throwing_element const element(101);
			vec.push_back(element);
			model.push_back(101);
		}
		break;

	case growing_operation::emplace:
		{
			auto const it = vec.emplace(vec.begin() + index, size_t{ 102 });
			REQUIRE(it == vec.begin() + index);
			model.insert(model.begin() + static_cast<ptrdiff_t>(index), 102);
		}
		break;

	case growing_operation::push_back_n:
		{
			throwing_element const element(103);
			vec.push_back_n(3, element);
			model.insert(model.end(), 3, 103);
		}
		break;

	case growing_operation::push_back_default:
		vec.push_back_default(3);
		model.insert(model.end(), 3, 0);
		break;

	case growing_operation::append_range:
		vec.append_range(range);
		model.insert(model.end(), range.begin(), range.end());
		break;

	case growing_operation::append_input_range:
		{
			std::ranges::subrange const input(
				input_only_iterator{ range.data() },
				input_only_sentinel{ range.data() + range.size() });

			size_t const old_size = vec.size();
			auto const it = vec.append_range(input);
			REQUIRE(it == vec.begin() + static_cast<ptrdiff_t>(old_size));
			model.insert(model.end(), range.begin(), range.end());
		}
		break;

	case growing_operation::insert_count:
		{
			throwing_element const element(104);
			auto const it = vec.insert(vec.begin() + index, 3, element);
			REQUIRE(it == vec.begin() + index);
			model.insert(model.begin() + static_cast<ptrdiff_t>(index), 3, 104);
		}
		break;

	case growing_operation::insert_default:
		{
			auto const it = vec.insert_default(vec.begin() + index, 3);
			REQUIRE(it == vec.begin() + index);
			model.insert(model.begin() + static_cast<ptrdiff_t>(index), 3, 0);
		}
		break;

	case growing_operation::insert_range:
		{
			auto const it = vec.insert_range(vec.begin() + index, range);
			REQUIRE(it == vec.begin() + index);
			model.insert(model.begin() + static_cast<ptrdiff_t>(index), range.begin(), range.end());
		}
		break;

	case growing_operation::insert_input_range:
		{
			std::ranges::subrange const input(
				input_only_iterator{ range.data() },
				input_only_sentinel{ range.data() + range.size() });
			static_assert(!std::ranges::sized_range<decltype(input)>);

			auto const it = vec.insert_range(vec.begin() + index, input);
			REQUIRE(it == vec.begin() + index);
			model.insert(model.begin() + static_cast<ptrdiff_t>(index), range.begin(), range.end());
		}
		break;

	case growing_operation::resize:
		vec.resize(vec.size() + 3);
		model.resize(model.size() + 3, 0);
		break;

	case growing_operation::resize_default:
		vec.resize_default(vec.size() + 3);
		model.resize(model.size() + 3, 0);
		break;

	case growing_operation::resize_value:
		{
			throwing_element const element(105);
			vec.resize(vec.size() + 3, element);
			model.resize(model.size() + 3, 105);
		}
		break;
	}
}

template<typename Vector>
void check_growing_operation_failure()
{
	growing_operation const operation = GENERATE(
		growing_operation::emplace_back,
		growing_operation::push_back_copy,
		growing_operation::emplace,
		growing_operation::push_back_n,
		growing_operation::push_back_default,
		growing_operation::append_range,
		growing_operation::append_input_range,
		growing_operation::insert_count,
		growing_operation::insert_default,
		growing_operation::insert_range,
		growing_operation::insert_input_range,
		growing_operation::resize,
		growing_operation::resize_default,
		growing_operation::resize_value);

	// 0 and 8 fill local storage of capacity 8 partially and completely.
	size_t const initial_size = GENERATE(as<size_t>(), 0, 3, 8);
	bool const spare_capacity = GENERATE(false, true);

	// Fail the first, second or third construction, or the allocation, or nothing.
	enum class failure { construction_0, construction_1, construction_2, allocation, none };
	failure const f = GENERATE(
		failure::construction_0,
		failure::construction_1,
		failure::construction_2,
		failure::allocation,
		failure::none);

	CAPTURE(operation, initial_size, spare_capacity, f);

	test::scoped_count const instance_count;
	{
		Vector vec;
		std::vector<size_t> model;

		if (spare_capacity)
		{
			vec.reserve(initial_size + 10);
		}
		for (size_t i = 0; i < initial_size; ++i)
		{
			vec.emplace_back(i);
			model.push_back(i);
		}

		std::vector<size_t> const before = model;
		bool threw = false;

		{
			failure_scope const scope(
				f <= failure::construction_2 ? static_cast<size_t>(f) : static_cast<size_t>(-1),
				f == failure::allocation ? 0 : static_cast<size_t>(-1));

			try
			{
				apply(operation, vec, model);
			}
			catch (std::runtime_error const&)
			{
				REQUIRE(f <= failure::construction_2);
				threw = true;
			}
			catch (std::bad_alloc const&)
			{
				REQUIRE(f == failure::allocation);
				threw = true;
			}
		}

		if (threw)
		{
			// The vector is unchanged.
			model = before;
		}
		CAPTURE(threw);

		REQUIRE(vec.size() == model.size());
		REQUIRE(std::ranges::equal(values(vec), model));
		REQUIRE(instance_count.count() == static_cast<test::detail::instance_count_type>(vec.size()));

		// The vector remains usable.
		vec.emplace_back(size_t{ 1000 });
		model.push_back(1000);
		REQUIRE(std::ranges::equal(values(vec), model));
	}
	REQUIRE(instance_count.empty());
}

// The move constructor throws once a given number of moves have succeeded.
struct throwing_move_element : test::counted
{
	static inline size_t s_moves_until_throw = std::numeric_limits<size_t>::max();

	size_t value = 0;

	throwing_move_element() = default;

	throwing_move_element(throwing_move_element&& other) noexcept(false)
		: test::counted(other)
		, value(other.value)
	{
		if (count_down(s_moves_until_throw))
		{
			throw std::runtime_error("move");
		}
	}

	throwing_move_element& operator=(throwing_move_element&&) = default;
};

} // namespace

TEST_CASE("vector growing operations that throw leave the vector unchanged", "[container][vector]")
{
	check_growing_operation_failure<small_vector<throwing_element, 0, failing_allocator>>();
}

TEST_CASE("small_vector growing operations that throw leave the vector unchanged", "[container][vector]")
{
	check_growing_operation_failure<small_vector<throwing_element, 8, failing_allocator>>();
}

TEST_CASE("vector::pop_back_value leaves the element in place when the move throws", "[container][vector]")
{
	test::scoped_count const instance_count;
	{
		small_vector<throwing_move_element, 4> vec;
		vec.push_back_default(3);
		for (size_t i = 0; i < 3; ++i)
		{
			vec[i].value = i;
		}

		throwing_move_element::s_moves_until_throw = 0;
		CHECK_THROWS_AS((void)vec.pop_back_value(), std::runtime_error);
		throwing_move_element::s_moves_until_throw = std::numeric_limits<size_t>::max();

		REQUIRE(vec.size() == 3);
		REQUIRE(std::ranges::equal(values(vec), std::vector<size_t>{ 0, 1, 2 }));
		REQUIRE(instance_count.count() == 3);

		throwing_move_element const element = vec.pop_back_value();
		REQUIRE(element.value == 2);
		REQUIRE(vec.size() == 2);
		REQUIRE(std::ranges::equal(values(vec), std::vector<size_t>{ 0, 1 }));
		REQUIRE(instance_count.count() == 3);
	}
	REQUIRE(instance_count.empty());
}

namespace {

// A bump allocator over a fixed buffer, which can resize its most recent allocation in place.
struct arena
{
	static constexpr size_t alignment = alignof(std::max_align_t);

	alignas(alignment) std::byte storage[4096];
	std::byte* pos = storage;
	std::byte* last = nullptr;

	size_t allocations = 0;
	size_t resizes = 0;
	size_t deallocations = 0;

	static size_t align(size_t const size)
	{
		return (size + alignment - 1) & ~(alignment - 1);
	}

	[[nodiscard]] size_t available(std::byte* const from) const
	{
		return static_cast<size_t>(storage + sizeof(storage) - from);
	}
};

struct arena_allocator
{
	arena* m_arena;

	[[nodiscard]] allocation allocate(size_t const min_size, size_t) const noexcept
	{
		arena& a = *m_arena;

		if (arena::align(min_size) > a.available(a.pos))
		{
			return allocation(nullptr);
		}

		a.last = a.pos;
		a.pos += arena::align(min_size);
		++a.allocations;

		return allocation(a.last, min_size);
	}

	[[nodiscard]] size_t resize(
		allocation const allocation,
		size_t const min_size,
		size_t) const noexcept
	{
		arena& a = *m_arena;

		if (allocation.storage != a.last || arena::align(min_size) > a.available(a.last))
		{
			return 0;
		}

		a.pos = a.last + arena::align(min_size);
		++a.resizes;

		return min_size;
	}

	void deallocate(allocation) const noexcept
	{
		++m_arena->deallocations;
	}
};
static_assert(resizing_allocator<arena_allocator>);

using arena_vector_types = std::tuple
<
	small_vector<trivial, 0, arena_allocator>,
	small_vector<trivial, 4, arena_allocator>,
	small_vector<non_trivial, 0, arena_allocator>,
	small_vector<non_trivial, 4, arena_allocator>
>;

} // namespace

TEMPLATE_LIST_TEST_CASE(
	"vector grows in place when the allocator can resize its allocation",
	"[container][vector]",
	arena_vector_types)
{
	using vector_type = TestType;

	test::scoped_count const instance_count;
	arena a;
	size_t other_allocations = 0;
	{
		vector_type vec(arena_allocator{ &a });

		// Grow out of the local storage, if any, and fill the heap storage.
		while (vec.size() <= local_capacity_v<vector_type>)
		{
			vec.push_back(vec.size());
		}
		REQUIRE(!is_local(vec));
		while (vec.size() < vec.capacity())
		{
			vec.push_back(vec.size());
		}

		REQUIRE(a.allocations == 1);
		REQUIRE(a.resizes == 0);

		auto const* const data = vec.data();
		size_t const size = vec.size();
		size_t const capacity = vec.capacity();

		SECTION("push_back")
		{
			vec.push_back(size);

			REQUIRE(a.resizes == 1);
			REQUIRE(vec.data() == data);
			REQUIRE(vec.capacity() > capacity);
			REQUIRE(std::ranges::equal(values(vec), std::views::iota(static_cast<size_t>(0), size + 1)));
		}

		SECTION("insert at the front")
		{
			vec.insert(vec.begin(), size);

			REQUIRE(a.resizes == 1);
			REQUIRE(vec.data() == data);
			REQUIRE(vec.capacity() > capacity);
			REQUIRE(vec[0].value == size);
			REQUIRE(std::ranges::equal(
				values(vec) | std::views::drop(1),
				std::views::iota(static_cast<size_t>(0), size)));
		}

		SECTION("reserve")
		{
			vec.reserve(capacity + 10);

			REQUIRE(a.resizes == 1);
			REQUIRE(vec.data() == data);
			REQUIRE(vec.capacity() >= capacity + 10);
			REQUIRE(std::ranges::equal(values(vec), std::views::iota(static_cast<size_t>(0), size)));
		}

		SECTION("clear, then reserve")
		{
			vec.clear();
			vec.reserve(capacity + 10);

			REQUIRE(a.resizes == 1);
			REQUIRE(vec.data() == data);
			REQUIRE(vec.capacity() >= capacity + 10);
			REQUIRE(vec.empty());
		}

		SECTION("the allocation cannot be resized")
		{
			// Another allocation after the vector's prevents resizing it in place.
			(void)arena_allocator{ &a }.allocate(1, 1);
			++other_allocations;

			vec.push_back(size);

			REQUIRE(a.resizes == 0);
			REQUIRE(a.allocations == 3);
			REQUIRE(a.deallocations == 1);
			REQUIRE(vec.data() != data);
			REQUIRE(vec.capacity() > capacity);
			REQUIRE(std::ranges::equal(values(vec), std::views::iota(static_cast<size_t>(0), size + 1)));
		}

		REQUIRE(a.allocations - a.deallocations == 1 + other_allocations);
	}
	REQUIRE(a.allocations - a.deallocations == other_allocations);
	REQUIRE(instance_count.empty());
}

namespace {

using test_allocator_vector_types = std::tuple
<
	small_vector<trivial, 0, test::allocator>,
	small_vector<trivial, 4, test::allocator>,
	small_vector<non_trivial, 0, test::allocator>,
	small_vector<non_trivial, 4, test::allocator>
>;

} // namespace

TEMPLATE_LIST_TEST_CASE(
	"growing an empty vector with heap storage frees the previous storage",
	"[container][vector]",
	test_allocator_vector_types)
{
	using vector_type = TestType;
	size_t const local_capacity = local_capacity_v<vector_type>;

	test::scoped_count const instance_count;
	test::allocation_scope const scope;
	{
		vector_type vec;

		SECTION("reserve twice")
		{
			vec.reserve(local_capacity + 10);
			vec.reserve(local_capacity + 100);
			REQUIRE(vec.capacity() >= local_capacity + 100);
		}

		SECTION("clear, then reserve")
		{
			for (size_t i = 0; i <= local_capacity; ++i)
			{
				vec.push_back(i);
			}
			vec.clear();
			vec.reserve(vec.capacity() + 100);
		}

		SECTION("pop_back to empty, then push_back past the capacity")
		{
			for (size_t i = 0; i <= local_capacity; ++i)
			{
				vec.push_back(i);
			}
			vec.pop_back(vec.size());

			size_t const capacity = vec.capacity();
			for (size_t i = 0; i <= capacity; ++i)
			{
				vec.push_back(i);
			}
			REQUIRE(std::ranges::equal(values(vec), std::views::iota(static_cast<size_t>(0), capacity + 1)));
		}

		REQUIRE(!is_local(vec));
		REQUIRE(scope.live_allocation_count() == 1);
	}
	REQUIRE(scope.live_allocation_count() == 0);
	REQUIRE(instance_count.empty());
}

namespace {

template<size_t Alignment>
struct alignas(Alignment) aligned_element
{
	size_t value;

	aligned_element(size_t const value)
		: value(value)
	{
	}
};

// A pointer-sized allocator, which forwards to new_allocator.
struct pointer_sized_allocator
{
	static constexpr bool is_propagatable = true;

	void* unused = nullptr;

	[[nodiscard]] allocation allocate(size_t const min_size, size_t const max_size) const noexcept
	{
		return new_allocator().allocate(min_size, max_size);
	}

	void deallocate(allocation const allocation) const noexcept
	{
		new_allocator().deallocate(allocation);
	}
};

template<typename Vector>
void check_layout()
{
	using element_type = typename Vector::value_type;

	Vector vec;
	for (size_t i = 0; i <= local_capacity_v<Vector> + 1; ++i)
	{
		vec.push_back(i);
		REQUIRE(reinterpret_cast<std::uintptr_t>(vec.data()) % alignof(element_type) == 0);
		REQUIRE(is_local(vec) == expect_local<Vector>(vec.size()));
	}
	REQUIRE(std::ranges::equal(
		values(vec),
		std::views::iota(static_cast<size_t>(0), local_capacity_v<Vector> + 2)));
}

} // namespace

TEST_CASE("vector adds layout padding only where needed", "[container][vector]")
{
	// An empty allocator takes no space.
	static_assert(sizeof(vector<int>) == 24);
	static_assert(sizeof(small_vector<int, 4>) == 32);
	static_assert(sizeof(small_vector<char, 3>) == 24);

	// A pointer-sized allocator needs no padding either.
	static_assert(sizeof(vector<int, arena_allocator>) == 32);
	static_assert(sizeof(small_vector<int, 4, arena_allocator>) == 40);

	using element_type = aligned_element<alignof(std::max_align_t)>;

	// The layout itself is checked by static assertions in small_vector.
	check_layout<small_vector<element_type, 0>>();
	check_layout<small_vector<element_type, 1>>();
	check_layout<small_vector<element_type, 0, pointer_sized_allocator>>();

	// The vector's members end 8 bytes past an alignment boundary of the elements.
	check_layout<small_vector<element_type, 1, pointer_sized_allocator>>();
	check_layout<small_vector<element_type, 3, pointer_sized_allocator>>();
}


TEMPLATE_LIST_TEST_CASE(
	"growing a vector that is not full allocates for its new size",
	"[container][vector]",
	vector_types)
{
	using vector_type = TestType;

	test::scoped_count const instance_count;
	{
		vector_type vec;
		vec.reserve(local_capacity_v<vector_type> + 10);
		size_t const capacity = vec.capacity();
		REQUIRE(capacity == local_capacity_v<vector_type> + 10);

		vec.push_back(static_cast<size_t>(0));
		vec.push_back(static_cast<size_t>(1));

		// The new capacity is the new size, or one and a half times the old capacity if larger.
		auto const expected_capacity = [&](size_t const new_size)
		{
			return std::max(capacity * 3 / 2, new_size);
		};

		SECTION("reserve")
		{
			vec.reserve(capacity + 100);
			REQUIRE(vec.capacity() == expected_capacity(capacity + 100));
		}

		SECTION("resize")
		{
			vec.resize(capacity + 50);
			REQUIRE(vec.capacity() == expected_capacity(capacity + 50));
		}

		SECTION("insert")
		{
			vec.insert_default(vec.end(), capacity + 50 - vec.size());
			REQUIRE(vec.size() == capacity + 50);
			REQUIRE(vec.capacity() == expected_capacity(capacity + 50));
		}

		SECTION("push_back when full")
		{
			while (vec.size() < capacity)
			{
				vec.push_back(vec.size());
			}
			vec.push_back(vec.size());
			REQUIRE(vec.capacity() == expected_capacity(capacity + 1));
		}

		REQUIRE(vec[0].value == 0);
		REQUIRE(vec[1].value == 1);
	}
	REQUIRE(instance_count.empty());
}
