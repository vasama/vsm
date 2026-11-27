#include <vsm/testing/scoped_allocate.hpp>

#include <vsm/impl/virtual_memory.hpp>

#include <algorithm>
#include <optional>
#include <unordered_map>

#include <cassert>
#include <cstring>

#ifdef NDEBUG
#	define vsm_assert(...) ((void)sizeof(__VA_ARGS__))
#else
#	define vsm_assert(...) (assert(__VA_ARGS__))
#endif

#if __SANITIZE_ADDRESS__
#	define vsm_has_address_sanitizer 1
#else
#	ifdef __has_feature
#		if __has_feature(address_sanitizer)
#			define vsm_has_address_sanitizer 1
#		else
#			define vsm_has_address_sanitizer 0
#		endif
#	else
#		define vsm_has_address_sanitizer 0
#	endif
#endif

#if vsm_has_address_sanitizer
#	include <sanitizer/asan_interface.h>
#endif

using namespace vsm;
using namespace vsm::test;

// NOLINTBEGIN(bugprone-throwing-static-initialization)
// NOLINTBEGIN(bugprone-exception-escape)

#if 0 // NOLINT(readability-avoid-unconditional-preprocessor-if)
#define vsm_printf(...) printf(__VA_ARGS__)
#else
#define vsm_printf(...) ((void)sizeof(__VA_ARGS__)) /* NOLINT(bugprone-sizeof-expression) */
#endif

namespace {

[[maybe_unused]]
static void* offset_ptr(void* const ptr, size_t const offset)
{
	return static_cast<unsigned char*>(ptr) + offset;
}

[[maybe_unused]]
static void* offset_ptr(void* const ptr, ptrdiff_t const offset)
{
	return static_cast<unsigned char*>(ptr) + offset;
}


// NOLINTNEXTLINE(readability-identifier-naming)
static size_t const page_size = virtual_page_size();

struct allocation_info
{
	size_t user_size;
	size_t real_size;
	bool allocated;

#if __INTELLISENSE__
	// https://developercommunity.visualstudio.com/t/EDG-rejects-parenthesized-aggregate-init/10732572
	allocation_info(auto...);
#endif
};

using allocation_map = std::unordered_map<void*, allocation_info>;

struct allocation_scope_info
{
	allocation_scope_info* prev;

	allocation_scope::options options;

	size_t total_allocation_count = 0;
	size_t total_allocation_size = 0;

	size_t live_allocation_count = 0;
	size_t live_allocation_size = 0;

	size_t last_requested_size = 0;

	allocation_map map;
};

static allocation_scope_info g_root_scope = {};
static allocation_scope_info* g_current_scope = &g_root_scope;

[[maybe_unused]] static constexpr unsigned char canary_value = 0xCD;

static void apply_canary(void* const data, size_t const size)
{
	if (size != 0)
	{
		vsm_printf("%p %08x   APPLY\n", data, static_cast<unsigned>(size));

#if vsm_has_address_sanitizer
		__asan_poison_memory_region(data, size);
#else
		std::memset(data, canary_value, size);
#endif
	}
}

static void check_canary(void const* const data, size_t const size)
{
	if (size != 0)
	{
		vsm_printf("%p %08x   CHECK\n", data, static_cast<unsigned>(size));

#if vsm_has_address_sanitizer
		__asan_unpoison_memory_region(data, size);
#else
		auto const beg = static_cast<unsigned char const*>(data);
		auto const end = beg + size;

		auto const it = std::find_if(
			beg,
			end,
			[](auto const x) { return x != canary_value; });

		vsm_assert(it == end);
#endif
	}
}

static size_t min_page_count(size_t const size)
{
	return (size + page_size - 1) / page_size;
}

static std::pair<size_t, size_t> pick_allocation_size(
	size_t const min_size,
	std::optional<size_t> const max_size,
	bool const maximize)
{
	size_t const size = maximize && max_size ? *max_size : min_size;
	size_t const page_count = min_page_count(min_size);
	return {maximize ? page_count * page_size : size, page_count};
}

static void* allocate_1(
	size_t const min_user_size,
	std::optional<size_t> const max_user_size,
	size_t& out_real_size) noexcept
{
	auto const scope = g_current_scope;

	scope->last_requested_size = min_user_size;

	if (scope->live_allocation_count >= scope->options.max_live_allocation_count ||
		scope->live_allocation_size >= scope->options.max_live_allocation_size)
	{
		return nullptr;
	}

	auto const [user_size, page_count] = pick_allocation_size(
		min_user_size,
		max_user_size,
		scope->options.maximize);

	void* const address = virtual_allocate((page_count + 2) * page_size);
	void* const commit_address = offset_ptr(address, page_size);

	size_t const commit_size = page_count * page_size;
	virtual_commit(commit_address, commit_size);

	size_t const canary_size = commit_size - user_size;
	size_t const user_offset = static_cast<size_t>(scope->options.reversed) * canary_size;
	size_t const canary_offset = static_cast<size_t>(!scope->options.reversed) * user_size;

	void* const user_address = offset_ptr(commit_address, user_offset);
	void* const canary_address = offset_ptr(commit_address, canary_offset);

	vsm_printf("%p %08x ACQ\n", user_address, static_cast<unsigned>(user_size));

	apply_canary(canary_address, canary_size);

	auto const [iterator, inserted] = scope->map.try_emplace(
		user_address,
		/* user_size: */ min_user_size,
		/* real_size: */ user_size,
		/* allocated: */ true);

	vsm_assert(inserted);

	++scope->total_allocation_count;
	scope->total_allocation_size += user_size;
	
	++scope->live_allocation_count;
	scope->live_allocation_size += user_size;

	out_real_size = user_size;
	return user_address;
}

static allocation_map::iterator deallocate_2(
	allocation_scope_info* const scope,
	allocation_map::iterator iterator)
{
	allocation_info& info = iterator->second;
	vsm_assert(info.allocated);

	void* const user_address = iterator->first;
	size_t const user_size = info.real_size;

	size_t const page_count = (user_size + page_size - 1) / page_size;
	size_t const commit_size = page_count * page_size;

	size_t const canary_size = commit_size - user_size;
	size_t const user_offset = static_cast<size_t>(scope->options.reversed) * canary_size;
	size_t const canary_offset = static_cast<size_t>(!scope->options.reversed) * user_size;

	void* const commit_address = offset_ptr(
		user_address,
		-static_cast<ptrdiff_t>(user_offset));

	void* const canary_address = offset_ptr(
		commit_address,
		static_cast<ptrdiff_t>(canary_offset));

	check_canary(canary_address, canary_size);

	if (scope->prev != nullptr)
	{
		virtual_decommit(commit_address, commit_size);
		info.allocated = false;
		++iterator;
	}
	else
	{
		void* const address = offset_ptr(
			commit_address,
			-static_cast<ptrdiff_t>(page_size));

		virtual_deallocate(
			address,
			(page_count + 2) * page_size);

		iterator = scope->map.erase(iterator);
	}

	--scope->live_allocation_count;
	scope->live_allocation_size -= user_size;

	return iterator;
}

static void deallocate_1(void* const user_address, std::optional<size_t> const user_size) noexcept
{
	if (user_size)
	{
		vsm_printf("%p %08x REL\n", user_address, static_cast<unsigned>(*user_size));
	}
	else
	{
		vsm_printf("%p ???????? REL\n", user_address);
	}

	auto const scope = g_current_scope;
	auto const it = scope->map.find(user_address);

	// Only allocations of the innermost scope may be deallocated.
	vsm_assert(it != scope->map.end());

	if (user_size)
	{
		vsm_assert(user_size >= it->second.user_size);
		vsm_assert(user_size <= it->second.real_size);
	}

	(void)deallocate_2(scope, it);
}

} // namespace

void* test::scoped_allocate_in_range(
	size_t const min_size,
	size_t const max_size,
	size_t& real_size) noexcept
{
	return allocate_1(min_size, max_size, real_size);
}

void* test::scoped_allocate_at_least(size_t const min_size, size_t& real_size) noexcept
{
	return allocate_1(min_size, std::nullopt, real_size);
}

void test::scoped_deallocate(void* const user_address) noexcept
{
	deallocate_1(user_address, std::nullopt);
}

void test::scoped_deallocate(void* const user_address, size_t const user_size) noexcept
{
	deallocate_1(user_address, user_size);
}

void test::scoped_deallocate_all() noexcept
{
	auto const scope = g_current_scope;

	vsm_printf("%p          REL ALL\n", static_cast<void*>(scope));

	for (auto it = scope->map.begin(); it != scope->map.end();)
	{
		it = it->second.allocated
			? deallocate_2(scope, it)
			: std::next(it);
	}

	vsm_assert(scope->live_allocation_count == 0);
	vsm_assert(scope->live_allocation_size == 0);
}


allocation_scope::allocation_scope(options const& options)
{
	auto const scope = new allocation_scope_info{ g_current_scope, options };
	m_scope = scope;
	g_current_scope = scope;
}

allocation_scope::~allocation_scope()
{
	auto const scope = static_cast<allocation_scope_info*>(m_scope);

	vsm_assert(scope->prev != nullptr);
	g_current_scope = scope->prev;

	for (auto const& [user_address, info] : scope->map)
	{
		size_t const user_size = info.user_size;

		vsm_printf("%p %08x LEAVE\n", user_address, static_cast<unsigned>(user_size));

		size_t const page_count = (user_size + page_size - 1) / page_size;
		size_t const commit_size = page_count * page_size;

		size_t const canary_size = commit_size - user_size;
		size_t const user_offset = static_cast<size_t>(scope->options.reversed) * canary_size;
		size_t const canary_offset = static_cast<size_t>(!scope->options.reversed) * user_size;

		void* const commit_address = offset_ptr(
			user_address,
			-static_cast<ptrdiff_t>(user_offset));

		if (info.allocated)
		{
			void* const canary_address = offset_ptr(
				commit_address,
				static_cast<ptrdiff_t>(canary_offset));

			check_canary(canary_address, canary_size);
		}

		void* const address = offset_ptr(
			commit_address,
			-static_cast<ptrdiff_t>(page_size));

		virtual_deallocate(
			address,
			(page_count + 2) * page_size);
	}
	scope->map.clear();

	delete scope;
}

size_t allocation_scope::total_allocation_count() const
{
	return static_cast<allocation_scope_info*>(m_scope)->total_allocation_count;
}

size_t allocation_scope::total_allocation_size() const
{
	return static_cast<allocation_scope_info*>(m_scope)->total_allocation_size;
}

size_t allocation_scope::live_allocation_count() const
{
	return static_cast<allocation_scope_info*>(m_scope)->live_allocation_count;
}

size_t allocation_scope::live_allocation_size() const
{
	return static_cast<allocation_scope_info*>(m_scope)->live_allocation_size;
}

size_t allocation_scope::last_requested_size() const
{
	return static_cast<allocation_scope_info*>(m_scope)->last_requested_size;
}

// NOLINTEND(bugprone-exception-escape)
// NOLINTEND(bugprone-throwing-static-initialization)
