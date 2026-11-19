#include <vsm/allocator.hpp>
#include <vsm/testing/instance_counter.hpp>

#include <catch2/catch_all.hpp>

#include <new>
#include <stdexcept>

using namespace vsm;

namespace {

// Forwards to new_allocator while counting allocations, and fails every allocation once the
// specified number of allocations has succeeded.
struct counting_allocator
{
	struct state
	{
		size_t allocations_until_failure = static_cast<size_t>(-1);
		size_t allocations = 0;
		size_t deallocations = 0;
	};

	state* m_state;

	[[nodiscard]] allocation allocate(size_t const min_size, size_t const max_size) const noexcept
	{
		if (m_state->allocations_until_failure == 0)
		{
			return allocation(nullptr);
		}
		--m_state->allocations_until_failure;

		allocation const result = new_allocator().allocate(min_size, max_size);
		if (result.storage != nullptr)
		{
			++m_state->allocations;
		}
		return result;
	}

	void deallocate(allocation const allocation) const noexcept
	{
		++m_state->deallocations;
		new_allocator().deallocate(allocation);
	}
};
static_assert(allocator<counting_allocator>);

// Allocators with the managed, monotonic and resizing operations, which are const or not. An
// allocator's operations must be const; a memory resource's need not be.
struct const_operations
{
	allocation allocate(size_t min_size, size_t max_size) const noexcept;
	void deallocate(allocation allocation) const noexcept;
	void deallocate_all() const noexcept;

	struct position_type {};
	position_type get_position() const noexcept;
	void reset_position(position_type position) const noexcept;

	size_t resize(allocation allocation, size_t min_size, size_t max_size) const noexcept;
};

struct non_const_operations
{
	allocation allocate(size_t min_size, size_t max_size) const noexcept;
	void deallocate(allocation allocation) const noexcept;
	void deallocate_all() noexcept;

	struct position_type {};
	position_type get_position() const noexcept;
	void reset_position(position_type position) noexcept;

	size_t resize(allocation allocation, size_t min_size, size_t max_size) noexcept;
};

static_assert(managed_allocator<const_operations>);
static_assert(monotonic_allocator<const_operations>);
static_assert(resizing_allocator<const_operations>);

static_assert(allocator<non_const_operations>);
static_assert(managed_memory_resource<non_const_operations>);
static_assert(monotonic_memory_resource<non_const_operations>);
static_assert(resizing_memory_resource<non_const_operations>);
static_assert(!managed_allocator<non_const_operations>);
static_assert(!monotonic_allocator<non_const_operations>);
static_assert(!resizing_allocator<non_const_operations>);

// basic_allocator makes the operations of the memory resource const.
static_assert(managed_allocator<basic_allocator<non_const_operations>>);
static_assert(monotonic_allocator<basic_allocator<non_const_operations>>);
static_assert(resizing_allocator<basic_allocator<non_const_operations>>);

struct throwing_constructor : test::counted
{
	int value;

	explicit throwing_constructor(int const value, bool const do_throw)
		: value(value)
	{
		if (do_throw)
		{
			throw std::runtime_error("constructor");
		}
	}
};

TEST_CASE("allocate_or_throw throws bad_alloc when the allocation fails", "[core][allocator]")
{
	counting_allocator::state state;
	counting_allocator const allocator{ &state };

	SECTION("success")
	{
		allocation const a = allocate_or_throw(allocator, 16);
		CHECK(a.storage != nullptr);
		CHECK(a.size >= 16);
		allocator.deallocate(a);

		allocation const b = allocate_or_throw(allocator, 16, 32);
		CHECK(b.storage != nullptr);
		CHECK(b.size >= 16);
		CHECK(b.size <= 32);
		allocator.deallocate(b);

		allocation const c = allocate_at_least_or_throw(allocator, 16);
		CHECK(c.storage != nullptr);
		CHECK(c.size >= 16);
		allocator.deallocate(c);
	}

	SECTION("failure")
	{
		state.allocations_until_failure = 0;

		CHECK_THROWS_AS((void)allocate_or_throw(allocator, 16), std::bad_alloc);
		CHECK_THROWS_AS((void)allocate_or_throw(allocator, 16, 32), std::bad_alloc);
		CHECK_THROWS_AS((void)allocate_at_least_or_throw(allocator, 16), std::bad_alloc);
	}

	CHECK(state.allocations == state.deallocations);
}

TEST_CASE("new_via constructs an object in storage from the allocator", "[core][allocator]")
{
	test::scoped_count const instance_count;
	counting_allocator::state state;
	counting_allocator const allocator{ &state };

	throwing_constructor* const object = new_via<throwing_constructor>(allocator, 42, false);
	REQUIRE(object != nullptr);
	CHECK(object->value == 42);
	CHECK(instance_count.count() == 1);
	CHECK(state.allocations == 1);

	delete_via(object, allocator);
	CHECK(instance_count.empty());
	CHECK(state.deallocations == 1);
}

TEST_CASE("new_via throws bad_alloc when the allocation fails", "[core][allocator]")
{
	test::scoped_count const instance_count;
	counting_allocator::state state;
	state.allocations_until_failure = 0;
	counting_allocator const allocator{ &state };

	CHECK_THROWS_AS((void)new_via<throwing_constructor>(allocator, 42, false), std::bad_alloc);
	CHECK(instance_count.empty());
	CHECK(state.allocations == 0);
}

TEST_CASE("new_via deallocates the storage when the constructor throws", "[core][allocator]")
{
	test::scoped_count const instance_count;
	counting_allocator::state state;
	counting_allocator const allocator{ &state };

	CHECK_THROWS_AS((void)new_via<throwing_constructor>(allocator, 42, true), std::runtime_error);
	CHECK(instance_count.empty());
	CHECK(state.allocations == 1);
	CHECK(state.deallocations == 1);
}

TEST_CASE("operator new with an allocator", "[core][allocator]")
{
	test::scoped_count const instance_count;
	counting_allocator::state state;
	counting_allocator const allocator{ &state };

	SECTION("throws bad_alloc when the allocation fails")
	{
		state.allocations_until_failure = 0;
		CHECK_THROWS_AS((void)::new (allocator) throwing_constructor(42, false), std::bad_alloc);
	}

	SECTION("returns null when the allocation fails, with std::nothrow")
	{
		state.allocations_until_failure = 0;
		CHECK(::new (allocator, std::nothrow) throwing_constructor(42, false) == nullptr);
	}

	CHECK(instance_count.empty());
}

} // namespace
