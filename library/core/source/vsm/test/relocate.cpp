#include <vsm/relocate.hpp>
#include <vsm/testing/instance_counter.hpp>

#include <catch2/catch_all.hpp>

#include <array>
#include <memory>
#include <stdexcept>
#include <string>

using namespace vsm;

namespace {

template<non_ref T>
class forward_pointer
{
	T* m_ptr;

public:
	using value_type = T;
	using difference_type = ptrdiff_t;

	forward_pointer() = default;

	forward_pointer(T* const ptr) noexcept
		: m_ptr(ptr)
	{
	}

	[[nodiscard]] T& operator*() const noexcept
	{
		return *m_ptr;
	}

	[[nodiscard]] T* operator->() const noexcept
	{
		return m_ptr;
	}

	forward_pointer& operator++() & noexcept
	{
		++m_ptr;
		return *this;
	}

	[[nodiscard]] forward_pointer operator++(int) & noexcept
	{
		auto result = *this;
		++m_ptr;
		return result;
	}

	friend bool operator==(forward_pointer const&, forward_pointer const&) = default;
};

TEST_CASE("relocate", "[core][relocate]")
{
	//TODO: Implement relocate unit tests
}

// Long enough not to fit in the small string buffer.
std::string long_string(size_t const i)
{
	return std::string(40, 'x') + std::to_string(i);
}

// The move constructor throws once a given number of moves have succeeded.
struct throwing_move : test::counted
{
	size_t& moves_until_throw;
	int value;

	explicit throwing_move(size_t& moves_until_throw, int const value)
		: moves_until_throw(moves_until_throw)
		, value(value)
	{
	}

	// If the body throws, the counted base is destroyed again.
	throwing_move(throwing_move&& other) noexcept(false)
		: test::counted(other)
		, moves_until_throw(other.moves_until_throw)
		, value(other.value)
	{
		if (moves_until_throw-- == 0)
		{
			throw std::runtime_error("move");
		}
	}

	throwing_move& operator=(throwing_move&&) = delete;
};

template<typename Relocate>
void check_relocation_failure(Relocate const relocate)
{
	static constexpr size_t size = 4;

	// Throw on the first, a middle and the last element.
	size_t const successful_moves = GENERATE(as<size_t>(), 0, 2, size - 1);
	CAPTURE(successful_moves);

	test::scoped_count const instance_count;
	size_t moves_until_throw = successful_moves;

	std::allocator<throwing_move> allocator;
	throwing_move* const src = allocator.allocate(size);
	throwing_move* const out = allocator.allocate(size);

	for (size_t i = 0; i < size; ++i)
	{
		std::construct_at(src + i, moves_until_throw, static_cast<int>(i));
	}
	REQUIRE(instance_count.count() == static_cast<std::make_signed_t<size_t>>(size));

	CHECK_THROWS_AS(relocate(src, size, out), std::runtime_error);

	// Both the relocated and the remaining source objects have been destroyed.
	CHECK(instance_count.empty());

	allocator.deallocate(out, size);
	allocator.deallocate(src, size);
}

TEST_CASE(
	"uninitialized_relocate destroys all objects when a relocation throws",
	"[core][relocate]")
{
	check_relocation_failure([](throwing_move* const src, size_t const size, throwing_move* const out)
	{
		uninitialized_relocate(src, src + size, out);
	});
}

TEST_CASE(
	"uninitialized_relocate_n destroys all objects when a relocation throws",
	"[core][relocate]")
{
	check_relocation_failure([](throwing_move* const src, size_t const size, throwing_move* const out)
	{
		uninitialized_relocate_n(src, size, out);
	});
}

TEST_CASE(
	"uninitialized_relocate_backward destroys all objects when a relocation throws",
	"[core][relocate]")
{
	check_relocation_failure([](throwing_move* const src, size_t const size, throwing_move* const out)
	{
		uninitialized_relocate_backward(src, src + size, out + size);
	});
}

TEST_CASE(
	"uninitialized_relocate_n relocates non-trivially relocatable objects",
	"[core][relocate]")
{
	static constexpr size_t size = 4;

	std::allocator<std::string> allocator;
	std::string* const src = allocator.allocate(size);
	std::string* const out = allocator.allocate(size);

	for (size_t i = 0; i < size; ++i)
	{
		std::construct_at(src + i, long_string(i));
	}

	auto const [src_end, out_end] = uninitialized_relocate_n(src, size, out);
	CHECK(src_end == src + size);
	CHECK(out_end == out + size);

	for (size_t i = 0; i < size; ++i)
	{
		CHECK(out[i] == long_string(i));
	}

	std::destroy_n(out, size);
	allocator.deallocate(out, size);
	allocator.deallocate(src, size);
}

TEST_CASE(
	"uninitialized_relocate_n relocates trivially relocatable objects through non-contiguous iterators",
	"[core][relocate]")
{
	std::array<int, 4> src = { 1, 2, 3, 4 };
	std::array<int, 4> out = {};

	auto const [src_end, out_end] = uninitialized_relocate_n(
		forward_pointer<int>(src.data()),
		src.size(),
		forward_pointer<int>(out.data()));

	CHECK(src_end == forward_pointer<int>(src.data() + src.size()));
	CHECK(out_end == forward_pointer<int>(out.data() + out.size()));
	CHECK(out == std::array<int, 4>{ 1, 2, 3, 4 });
}

} // namespace
