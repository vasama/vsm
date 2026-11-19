#include <vsm/offset_ptr.hpp>

#include <catch2/catch_all.hpp>

using namespace vsm;

namespace {

static void magic_memcpy(void* const dst, void const* const src, size_t const size)
{
	static constinit void*       volatile s_dst = nullptr;
	static constinit void const* volatile s_src = nullptr;

	s_dst = dst;
	s_src = src;

	std::memcpy(s_dst, s_src, size);

	s_dst = nullptr;
	s_src = nullptr;
}

struct s
{
	offset_ptr<s> peer;
};

struct pair
{
	s a;
	s b;
};

TEST_CASE("offset_ptr memcpy", "[offset_ptr]")
{
	pair a;
	a.a.peer = &a.b;
	a.b.peer = &a.a;

	pair b;
	magic_memcpy(&b, &a, sizeof(pair));

	REQUIRE(b.a.peer.get() == &b.b);
	REQUIRE(b.b.peer.get() == &b.a);
}

TEST_CASE("offset_ptr null", "[offset_ptr]")
{
	int value = 0;

	offset_ptr<int> const from_nullptr = nullptr;
	CHECK(from_nullptr.get() == nullptr);
	CHECK(from_nullptr == nullptr);
	CHECK(!from_nullptr);

	int* const null = nullptr;
	offset_ptr<int> const from_null_pointer = null;
	CHECK(from_null_pointer.get() == nullptr);
	CHECK(from_null_pointer == from_nullptr);

	offset_ptr<int> const copy = from_null_pointer;
	CHECK(copy.get() == nullptr);

	offset_ptr<int> ptr = &value;
	CHECK(ptr.get() == &value);
	CHECK(ptr != nullptr);
	CHECK(static_cast<bool>(ptr));

	ptr = nullptr;
	CHECK(ptr.get() == nullptr);

	ptr = &value;
	ptr = null;
	CHECK(ptr.get() == nullptr);

	ptr = &value;
	ptr = copy;
	CHECK(ptr.get() == nullptr);

	offset_ptr<int const> converted = from_nullptr;
	CHECK(converted.get() == nullptr);
	converted = offset_ptr<int>(&value);
	CHECK(converted.get() == &value);
	converted = from_nullptr;
	CHECK(converted.get() == nullptr);
}

TEST_CASE("offset_ptr arithmetic", "[offset_ptr]")
{
	int array[4] = { 10, 11, 12, 13 };

	offset_ptr<int> ptr = &array[1];
	CHECK(*ptr == 11);
	CHECK(ptr[1] == 12);
	CHECK(ptr + 2 == &array[3]);
	CHECK(2 + ptr == &array[3]);
	CHECK(ptr - 1 == &array[0]);

	ptr += 2;
	CHECK(ptr.get() == &array[3]);
	ptr -= 3;
	CHECK(ptr.get() == &array[0]);

	offset_ptr<int> const other = &array[2];
	CHECK(other - ptr == 2);
	CHECK(other - &array[0] == 2);
	CHECK(&array[3] - other == 1);
	CHECK(ptr < other);
	CHECK(ptr != other);
}

struct self_referencing
{
	offset_ptr<self_referencing> next;
};

TEST_CASE("offset_ptr can point to itself", "[offset_ptr]")
{
	// E.g. a circular list of one element.
	self_referencing node;
	node.next = &node;
	CHECK(node.next.get() == &node);
	CHECK(node.next != nullptr);
}

} // namespace
