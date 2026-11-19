#include <vsm/flags.hpp>

#include <catch2/catch_all.hpp>

using namespace vsm;

namespace {

enum class e
{
	a               = 1 << 0,
	b               = 1 << 1,
	c               = 1 << 2,

	ab              = a | b,
	ac              = a | c,
	bc              = b | c,
	abc             = a | b | c,
};
vsm_flag_enum(e);

TEST_CASE("any_flags", "[flags]")
{
	CHECK(any_flags(e::ab, e::a));
	CHECK(any_flags(e::ab, e::b));
	CHECK(!any_flags(e::ab, e::c));
}

TEST_CASE("all_flags", "[flags]")
{
	CHECK(all_flags(e::ab, e::a));
	CHECK(all_flags(e::ab, e::b));
	CHECK(all_flags(e::ab, e::ab));
	CHECK(!all_flags(e::ab, e::c));
	CHECK(!all_flags(e::ab, e::ac));
	CHECK(!all_flags(e::ab, e::bc));
	CHECK(!all_flags(e::ab, e::abc));

	CHECK(all_flags(e::abc, e::a));
	CHECK(all_flags(e::abc, e::b));
	CHECK(all_flags(e::abc, e::c));
	CHECK(all_flags(e::abc, e::ac));
	CHECK(all_flags(e::abc, e::bc));
	CHECK(all_flags(e::abc, e::abc));
}

TEST_CASE("no_flags", "[flags]")
{
	CHECK(no_flags(e::ab, e::c));
	CHECK(!no_flags(e::ab, e::a));
	CHECK(!no_flags(e::ab, e::bc));
}

TEST_CASE("set_flags", "[flags]")
{
	CHECK(set_flags(e::ab, e::c, true) == e::abc);
	CHECK(set_flags(e::ab, e::c, false) == e::ab);
	CHECK(set_flags(e::abc, e::bc, false) == e::a);
	CHECK(set_flags(e::abc, e::bc, true) == e::abc);
	CHECK(set_flags(e::a, e::bc, true) == e::abc);
}

TEST_CASE("flag enum operators", "[flags]")
{
	CHECK((e::ab & e::bc) == e::b);
	CHECK((e::a | e::c) == e::ac);
	CHECK((e::ab ^ e::bc) == e::ac);
	CHECK((~e::a & e::abc) == e::bc);

	e x = e::ab;
	CHECK(&(x &= e::bc) == &x);
	CHECK(x == e::b);

	CHECK(&(x |= e::c) == &x);
	CHECK(x == e::bc);

	CHECK(&(x ^= e::abc) == &x);
	CHECK(x == e::a);
}

struct flags_holder
{
	enum class f : unsigned char
	{
		x = 1 << 0,
		y = 1 << 7,
	};
	vsm_flag_enum_friend(f);
};

TEST_CASE("flag enum friend operators", "[flags]")
{
	using f = flags_holder::f;

	f v = f::x | f::y;
	CHECK(all_flags(v, f::y));

	v &= ~f::y;
	CHECK(v == f::x);

	v ^= f::y;
	CHECK(set_flags(v, f::x, false) == f::y);
}

} // namespace
