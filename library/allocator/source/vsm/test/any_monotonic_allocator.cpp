#include <vsm/any_monotonic_allocator.hpp>

#include <vsm/testing/allocator.hpp>

#include <catch2/catch_all.hpp>

#include <span>

using namespace vsm;

namespace {

class test_resource
{
	std::byte* m_pos;
	std::byte* m_end;

public:
	class position_type
	{
		[[maybe_unused]] std::byte* pos;
	};

	// The number of deallocate calls and the last allocation passed to deallocate.
	size_t deallocate_count = 0;
	allocation last_deallocation = allocation(nullptr);

	explicit test_resource(std::span<std::byte> const storage) noexcept
		: m_pos(storage.data())
		, m_end(storage.data() + storage.size())
	{
	}

	allocation allocate(size_t const min_size, size_t const max_size) noexcept
	{
		size_t const available_size = static_cast<size_t>(m_end - m_pos);

		if (min_size > available_size)
		{
			return allocation(nullptr);
		}

		size_t const size = std::min(max_size, available_size);
		return allocation(std::exchange(m_pos, m_pos + size), size);
	}

	void deallocate(allocation const allocation) noexcept
	{
		++deallocate_count;
		last_deallocation = allocation;
	}

	// Resizes the most recent allocation in place.
	[[nodiscard]] size_t resize(
		allocation const allocation,
		size_t const min_size,
		size_t const max_size) noexcept
	{
		std::byte* const storage = static_cast<std::byte*>(allocation.storage);

		if (storage + allocation.size != m_pos)
		{
			return 0;
		}

		size_t const available_size = static_cast<size_t>(m_end - storage);

		if (min_size > available_size)
		{
			return 0;
		}

		size_t const size = std::min(max_size, available_size);
		m_pos = storage + size;
		return size;
	}

	[[nodiscard]] position_type get_position() const noexcept
	{
		return std::bit_cast<position_type>(m_pos);
	}

	void reset_position(position_type const pos) noexcept
	{
		m_pos = std::bit_cast<std::byte*>(pos);
	}
};
static_assert(monotonic_memory_resource<test_resource>);
static_assert(resizing_memory_resource<test_resource>);
static_assert(!resizing_memory_resource<test_resource const>);
static_assert(monotonic_allocator<basic_allocator<test_resource>>);
static_assert(resizing_allocator<basic_allocator<test_resource>>);

TEST_CASE("any_monotonic_allocator", "[any][allocator]")
{
	std::byte arena_storage[256];
	test_resource arena(arena_storage);

	(void)any_allocator(any_monotonic_allocator(arena));

	any_monotonic_allocator monotonic_allocator(arena);
	any_allocator allocator(monotonic_allocator);
}

TEST_CASE("any_monotonic_allocator forwards to the memory resource", "[any][allocator]")
{
	std::byte arena_storage[256];
	test_resource arena(arena_storage);

	bool const by_value = GENERATE(false, true);
	CAPTURE(by_value);

	// Either a reference to the resource, or an allocator stored by value in the any_ref.
	any_monotonic_allocator const allocator = by_value
		? any_monotonic_allocator(basic_allocator<test_resource>(arena))
		: any_monotonic_allocator(arena);

	allocation const a = allocator.allocate(16, 16);
	REQUIRE(a.storage == arena_storage);
	REQUIRE(a.size == 16);

	allocation const b = allocator.allocate(32, 32);
	REQUIRE(b.storage == arena_storage + 16);
	REQUIRE(b.size == 32);

	SECTION("allocate returns the size allocated")
	{
		allocation const c = allocator.allocate(8, 1000);
		REQUIRE(c.storage == arena_storage + 48);
		REQUIRE(c.size == 256 - 48);

		REQUIRE(allocator.allocate(1, 1).storage == nullptr);
	}

	SECTION("deallocate")
	{
		allocator.deallocate(a);
		REQUIRE(arena.deallocate_count == 1);
		REQUIRE(arena.last_deallocation.storage == a.storage);
		REQUIRE(arena.last_deallocation.size == a.size);
	}

	SECTION("resize")
	{
		// Only the most recent allocation can be resized.
		REQUIRE(allocator.resize(a, 64, 64) == 0);

		REQUIRE(allocator.resize(b, 48, 64) == 64);
		REQUIRE(allocator.allocate(1, 1).storage == arena_storage + 16 + 64);

		REQUIRE(allocator.resize(allocation(arena_storage + 16 + 64, 1), 1000, 1000) == 0);
	}

	SECTION("get_position and reset_position")
	{
		auto const position = allocator.get_position();

		allocation const c = allocator.allocate(64, 64);
		REQUIRE(c.storage == arena_storage + 48);

		// Resetting to an earlier position reuses the storage allocated after it.
		allocator.reset_position(position);
		REQUIRE(allocator.allocate(8, 8).storage == arena_storage + 48);
	}

	SECTION("conversion to any_allocator")
	{
		any_allocator const any = allocator;

		allocation const c = any.allocate(8, 8);
		REQUIRE(c.storage == arena_storage + 48);

		REQUIRE(any.resize(c, 16, 16) == 16);
		REQUIRE(allocator.allocate(1, 1).storage == arena_storage + 48 + 16);

		any.deallocate(c);
		REQUIRE(arena.deallocate_count == 1);
		REQUIRE(arena.last_deallocation.storage == c.storage);
	}
}

} // namespace
