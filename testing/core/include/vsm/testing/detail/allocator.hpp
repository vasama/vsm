#pragma once

#include <vsm/allocator.hpp>
#include <vsm/testing/scoped_allocate.hpp>

namespace vsm::test {

class allocator
{
public:
	static constexpr bool is_always_equal = true;
	static constexpr bool is_propagatable = true;

	[[nodiscard]] allocation allocate(
		size_t const min_size,
		size_t const max_size) const noexcept
	{
		size_t real_size = 0;
		void* const storage = test::scoped_allocate_in_range(min_size, max_size, real_size);
		return allocation(storage, real_size);
	}

	void deallocate(allocation const allocation) const noexcept
	{
		test::scoped_deallocate(allocation.storage, allocation.size);
	}

	void deallocate_all() const noexcept
	{
		test::scoped_deallocate_all();
	}
};

} // namespace vsm::test
