#include <vsm/memory.hpp>

using namespace vsm;
using namespace vsm::detail;

void detail::_memswap(
	unsigned char* vsm_restrict l,
	unsigned char* vsm_restrict r,
	size_t const size) noexcept
{
	static constexpr size_t block_size = _memswap_inline_threshold;

	unsigned char tmp_buffer[block_size];
	size_t offset = 0;

	for (size_t const block_end = size - size % block_size; offset < block_end; offset += block_size)
	{
		std::memcpy(tmp_buffer, l + offset, block_size);
		std::memcpy(l + offset, r + offset, block_size);
		std::memcpy(r + offset, tmp_buffer, block_size);
	}

	if (size_t const remaining = size - offset)
	{
		_memswap_inline(l + offset, r + offset, remaining);
	}
}
