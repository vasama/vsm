#pragma once

#include <memory>

#include <cstddef>

namespace vsm::test {

[[nodiscard]] void* scoped_allocate_in_range(
	size_t min_size,
	size_t max_size,
	size_t& real_size) noexcept;

[[nodiscard]] void* scoped_allocate_at_least(size_t min_size, size_t& real_size) noexcept;

#if __cpp_lib_allocate_at_least
[[nodiscard]] inline std::allocation_result<void*>
scoped_allocate_at_least(size_t const min_size) noexcept
{
	size_t real_size = 0;
	void* const storage = scoped_allocate_at_least(min_size, real_size);
	return std::allocation_result<void*>(storage, real_size);
}
#endif

[[nodiscard]] inline void* scoped_allocate(size_t const size) noexcept
{
	size_t real_size;
	return scoped_allocate_in_range(size, size, real_size);
}

void scoped_deallocate(void* storage) noexcept;
void scoped_deallocate(void* storage, size_t size) noexcept;

void scoped_deallocate_all() noexcept;


class allocation_scope
{
	void* m_scope;

public:
	struct options
	{
		bool reversed = false;
		bool maximize = false;

		size_t max_live_allocation_count = static_cast<size_t>(-1);
		size_t max_live_allocation_size = static_cast<size_t>(-1);
	};

	allocation_scope()
		: allocation_scope(options())
	{
	}

	allocation_scope(options const& options);

	allocation_scope(allocation_scope const&) = delete;
	allocation_scope& operator=(allocation_scope const&) = delete;

	~allocation_scope();

	[[nodiscard]] size_t total_allocation_count() const;
	[[nodiscard]] size_t total_allocation_size() const;

	[[nodiscard]] size_t live_allocation_count() const;
	[[nodiscard]] size_t live_allocation_size() const;

	[[nodiscard]] size_t last_requested_size() const;
};

} // namespace vsm::test
