#include <vsm/any.hpp>

#include <vsm/testing/instance_counter.hpp>

#include <catch2/catch_all.hpp>

using namespace vsm;

namespace {

struct my_add
{
	using signature_type = int(int) const;

	template<typename T>
	static int invoke(T const& adder, int const value)
		requires requires { { adder.add(value) } -> std::convertible_to<int>; }
	{
		return adder.add(value);
	}
};

struct my_multiply
{
	using signature_type = int(int) const;

	template<typename T>
	static int invoke(T const& multiplier, int const value)
	{
		return multiplier.multiply(value);
	}
};

struct my_adder
{
	int addend;

	[[nodiscard]] int add(int const operand) const
	{
		return operand + addend;
	}
};

struct my_adder_multiplier
{
	int addend;
	int multiplicand;

	[[nodiscard]] int add(int const operand) const
	{
		return operand + addend;
	}

	[[nodiscard]] int multiply(int const operand) const
	{
		return operand * multiplicand;
	}
};

template<typename T>
struct alignas(256) large : T {};


TEST_CASE("any can be default-constructed", "[any]")
{
	any<my_add> any;
	REQUIRE(!any);
}

TEST_CASE("any can be constructed", "[any]")
{
	any<my_add> any(my_adder(42));
	REQUIRE(any);
	REQUIRE(any.invoke<my_add>(1) == 43);
}

TEST_CASE("any can be constructed from a large object", "[any]")
{
	any<my_add> any(large<my_adder>{ 42 });
	REQUIRE(any);
	REQUIRE(any.invoke<my_add>(1) == 43);
}

TEST_CASE("any can be constructed explicitly", "[any]")
{
	any<my_add> any(std::in_place_type<my_adder const>, 42);
	REQUIRE(any);
	REQUIRE(any.invoke<my_add>(1) == 43);
}

TEST_CASE("any can be move-constructed", "[any]")
{
	any<my_add> any_1(my_adder(42));
	any<my_add> any_2(vsm_move(any_1));

	REQUIRE(!any_1);
	REQUIRE(any_2);
	REQUIRE(any_2.invoke<my_add>(1) == 43);
}

TEST_CASE("any can be move-constructed from a superset", "[any]")
{
	any<my_add, my_multiply> any_1(my_adder_multiplier(42));
	any<my_add> any_2(vsm_move(any_1));

	REQUIRE(!any_1);
	REQUIRE(any_2);
	REQUIRE(any_2.invoke<my_add>(1) == 43);
}

TEST_CASE("any can be move-constructed from a larger one", "[any]")
{
	basic_any<16, my_add> any_1(my_adder(42));
	basic_any<32, my_add> any_2(vsm_move(any_1));

	REQUIRE(!any_1);
	REQUIRE(any_2);
	REQUIRE(any_2.invoke<my_add>(1) == 43);
}

struct counted_adder : test::counted
{
	int addend;

	explicit counted_adder(int const addend)
		: addend(addend)
	{
	}

	counted_adder(counted_adder const& other)
		: test::counted(other)
		, addend(other.addend)
	{
	}

	[[nodiscard]] int add(int const operand) const
	{
		return operand + addend;
	}
};

struct alignas(256) large_counted_adder : counted_adder
{
	using counted_adder::counted_adder;
};

TEST_CASE("any destroys a non-trivially destructible value", "[any]")
{
	bool const is_large = GENERATE(false, true);
	CAPTURE(is_large);

	auto const make = [&](int const addend) -> any<my_add>
	{
		if (is_large)
		{
			return any<my_add>(std::in_place_type<large_counted_adder>, addend);
		}
		else
		{
			return any<my_add>(std::in_place_type<counted_adder>, addend);
		}
	};

	test::scoped_count const count;
	{
		any<my_add> a = make(1);
		REQUIRE(count.count() == 1);
		REQUIRE(a.invoke<my_add>(1) == 2);

		// Assigning a new value destroys the previous one.
		a = counted_adder(2);
		REQUIRE(count.count() == 1);
		REQUIRE(a.invoke<my_add>(1) == 3);

		// Move assignment destroys the previous value and transfers the new one.
		any<my_add> b = make(3);
		REQUIRE(count.count() == 2);
		a = vsm_move(b);
		REQUIRE(!b);
		REQUIRE(count.count() == 1);
		REQUIRE(a.invoke<my_add>(1) == 4);
	}
	REQUIRE(count.count() == 0);
}

TEST_CASE("any with no inline capacity", "[any]")
{
	test::scoped_count const count;
	{
		basic_any<0, my_add> a(counted_adder(42));
		REQUIRE(a);
		REQUIRE(a.invoke<my_add>(1) == 43);
		REQUIRE(count.count() == 1);

		basic_any<0, my_add> b(vsm_move(a));
		REQUIRE(!a);
		REQUIRE(b.invoke<my_add>(1) == 43);
		REQUIRE(count.count() == 1);

		basic_any<16, my_add> c(vsm_move(b));
		REQUIRE(!b);
		REQUIRE(c.invoke<my_add>(1) == 43);
		REQUIRE(count.count() == 1);
	}
	REQUIRE(count.count() == 0);
}

} // namespace
