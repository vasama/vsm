#pragma once

#include <vsm/memory.hpp>
#include <vsm/relocate.hpp>
#include <vsm/standard.hpp>

namespace vsm {

struct swap_t
{
	explicit swap_t() = default;

	template<non_cvref T>
		requires std::is_swappable_v<T>
	vsm_static_operator constexpr void operator()(T& lhs, T& rhs) vsm_static_operator_const
		noexcept(std::is_nothrow_swappable_v<T>)
	{
		vsm_if_consteval
		{
			using std::swap;
			swap(lhs, rhs);
		}
		else
		{
			if constexpr (is_bitwise_relocatable_v<T>)
			{
				T* const lhs_ptr = std::addressof(lhs);
				T* const rhs_ptr = std::addressof(rhs);

				if (lhs_ptr != rhs_ptr)
				{
					memswap_constant<sizeof(T)>(lhs_ptr, rhs_ptr);
				}
			}
			else
			{
				using std::swap;
				swap(lhs, rhs);
			}
		}
	}
};

inline constexpr swap_t swap{};

} // namespace vsm
