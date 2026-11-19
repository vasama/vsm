#include <vsm/casting.hpp>

#include <catch2/catch_all.hpp>

#include <exception>
#include <memory>

using namespace vsm;

namespace {

class shape
{
protected:
	enum class kind
	{
		circle,
		rectangle,
		square,
	};

private:
	kind m_kind;

protected:
	explicit shape(kind const kind)
		: m_kind(kind)
	{
	}

	shape([[maybe_unused]] shape const& other)
	{
	}

	shape& operator=([[maybe_unused]] shape const& other) &
	{
		return *this;
	}

	static kind get_kind(shape const& shape)
	{
		return shape.m_kind;
	}
};

class circle : public shape
{
public:
	circle()
		: shape(kind::circle)
	{
	}

	static bool is(casting::member_t, shape const& shape)
	{
		return get_kind(shape) == kind::circle;
	}
};

class rectangle : public shape
{
public:
	rectangle()
		: shape(kind::rectangle)
	{
	}

	static bool is(casting::member_t, shape const& shape)
	{
		return get_kind(shape) == kind::rectangle;
	}
};

// Implements try_cast instead of is.
class square : public shape
{
public:
	square()
		: shape(kind::square)
	{
	}

	static square const* try_cast(casting::member_t, shape const& shape)
	{
		return get_kind(shape) == kind::square
			? static_cast<square const*>(&shape)
			: nullptr;
	}
};


TEST_CASE("casting - shapes", "[casting]")
{
	circle c;
	rectangle r;

	bool const is_circle = GENERATE(1, 0);

	shape* const p = is_circle
		? static_cast<shape*>(&c)
		: static_cast<shape*>(&r);

	SECTION("is")
	{
		REQUIRE(is<circle>(p) == is_circle);
		REQUIRE(is<rectangle>(p) == !is_circle);
	}

	SECTION("cast")
	{
		if (is_circle)
		{
			std::same_as<circle*> auto const q = cast<circle>(p);
			REQUIRE(q == &c);
		}
		else
		{
			std::same_as<rectangle*> auto const q = cast<rectangle>(p);
			REQUIRE(q == &r);
		}
	}

	SECTION("try_cast")
	{
		SECTION("circle")
		{
			std::same_as<circle*> auto const q = try_cast<circle>(p);
			if (is_circle)
			{
				REQUIRE(q == &c);
			}
			else
			{
				REQUIRE(q == nullptr);
			}
		}

		SECTION("rectangle")
		{
			std::same_as<rectangle*> auto const q = try_cast<rectangle>(p);
			if (is_circle)
			{
				REQUIRE(q == nullptr);
			}
			else
			{
				REQUIRE(q == &r);
			}
		}
	}
}

TEST_CASE("casting - null pointers", "[casting]")
{
	shape* const p = nullptr;

	CHECK(!is<circle>(p));

	std::same_as<circle*> auto const q = cast<circle>(p);
	CHECK(q == nullptr);

	std::same_as<circle*> auto const t = try_cast<circle>(p);
	CHECK(t == nullptr);

	std::shared_ptr<shape> const sp;
	CHECK(!is<circle>(sp));
	CHECK(cast<circle>(sp) == nullptr);
	CHECK(try_cast<circle>(sp) == nullptr);
}

TEST_CASE("casting - shared_ptr", "[casting]")
{
	std::shared_ptr<shape> const sp = std::make_shared<circle>();

	CHECK(is<circle>(sp));

	std::same_as<std::shared_ptr<circle>> auto const q = cast<circle>(sp);
	CHECK(q.get() == static_cast<circle*>(sp.get()));
	CHECK(q.use_count() == 2);

	CHECK(try_cast<rectangle>(sp) == nullptr);
}

TEST_CASE("casting - references", "[casting]")
{
	circle c;
	shape& s = c;

	std::same_as<circle&> decltype(auto) q = cast<circle>(s);
	CHECK(&q == &c);

	std::same_as<circle&> decltype(auto) tc = try_cast<circle>(s);
	CHECK(&tc == &c);

	square sq;
	shape& s2 = sq;

	CHECK(is<square>(s2));
	CHECK(!is<square>(s));

	std::same_as<square&> decltype(auto) t = try_cast<square>(s2);
	CHECK(&t == &sq);

	std::same_as<square const&> decltype(auto) ct = try_cast<square>(static_cast<shape const&>(s2));
	CHECK(&ct == &sq);

	CHECK_THROWS_AS((void)try_cast<square>(s), casting::bad_cast);
	CHECK_THROWS_AS((void)try_cast<circle>(s2), casting::bad_cast);
}

TEST_CASE("casting - bad_cast is a std::exception", "[casting]")
{
	circle c;
	shape& s = c;

	CHECK(std::is_base_of_v<std::exception, casting::bad_cast>);

	CHECK(std::is_convertible_v<casting::bad_cast*, std::exception*>);
	CHECK_THROWS_AS((void)try_cast<square>(s), std::exception);
	CHECK_THROWS_WITH((void)try_cast<square>(s), "the requested type cast was not valid");
}

} // namespace
