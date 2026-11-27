#include <vsm/function.hpp>

#include <vsm/testing/allocator.hpp>
#include <vsm/testing/instance_counter.hpp>

#include <catch2/catch_all.hpp>

#include <stdexcept>

using namespace vsm;

namespace {

using function_type = function<int(int)>;

struct adder
{
	int x;

	explicit adder(int const x)
		: x(x)
	{
	}

	int operator()(int y) const
	{
		return x + y;
	}
};

struct alignas(256) big_adder : adder
{
	using adder::adder;
};

TEST_CASE("function", "[function]")
{
	test::allocation_scope const scope;
	{
		function<int(int)> f;
		size_t expected_allocation_count = 0;

		SECTION("static storage")
		{
			f = adder(7);
		}

		SECTION("dynamic storage")
		{
			f = decltype(f)(test::allocator(), big_adder(7));
			expected_allocation_count = 1;
		}

		REQUIRE(f(42) == 49);
		REQUIRE(scope.live_allocation_count() == expected_allocation_count);
	}
	REQUIRE(scope.live_allocation_count() == 0);
}

struct counted_adder : test::counted
{
	int x;

	explicit counted_adder(int const x)
		: x(x)
	{
	}

	int operator()(int const y) const
	{
		return x + y;
	}
};

struct alignas(256) big_counted_adder : counted_adder
{
	using counted_adder::counted_adder;
};

TEST_CASE("function can be move assigned", "[function]")
{
	enum class kind { empty, local, dynamic };

	kind const target_kind = GENERATE(kind::empty, kind::local, kind::dynamic);
	kind const source_kind = GENERATE(kind::empty, kind::local, kind::dynamic);
	CAPTURE(target_kind, source_kind);

	auto const make = [](kind const k, int const x) -> function_type
	{
		switch (k)
		{
		case kind::empty:
			return function_type();
		case kind::local:
			return function_type(counted_adder(x));
		case kind::dynamic:
			return function_type(test::allocator(), big_counted_adder(x));
		}
		return function_type();
	};

	test::allocation_scope const scope;
	test::scoped_count const count;
	{
		function_type target = make(target_kind, 1);
		function_type source = make(source_kind, 2);

		target = vsm_move(source);

		CHECK(!source);
		CHECK(static_cast<bool>(target) == (source_kind != kind::empty));
		if (source_kind != kind::empty)
		{
			CHECK(target(40) == 42);
		}

		// The previous target was destroyed.
		CHECK(count.count() == (source_kind != kind::empty ? 1 : 0));
		CHECK(scope.live_allocation_count() == (source_kind == kind::dynamic ? 1 : 0));

		function_type moved = vsm_move(target);
		CHECK(!target);
		if (source_kind != kind::empty)
		{
			CHECK(moved(40) == 42);
		}
	}
	CHECK(count.count() == 0);
	CHECK(scope.live_allocation_count() == 0);
}

// Volatile so that the optimizer cannot prove the copy constructor never returns.
volatile bool throwing_copy_adder_throws = true;

struct throwing_copy_adder : test::counted
{
	int x;

	explicit throwing_copy_adder(int const x)
		: x(x)
	{
	}

	throwing_copy_adder(throwing_copy_adder const& other)
		: test::counted(other)
		, x(other.x)
	{
		if (throwing_copy_adder_throws)
		{
			throw std::runtime_error("copy");
		}
	}

	int operator()(int const y) const
	{
		return x + y;
	}
};

TEST_CASE("function construction from a throwing callable", "[function]")
{
	test::scoped_count const count;
	{
		throwing_copy_adder const callable(1);
		CHECK_THROWS_AS(function_type(callable), std::runtime_error);
		CHECK(count.count() == 1);
	}
	CHECK(count.count() == 0);
}

} // namespace
