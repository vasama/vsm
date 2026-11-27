#pragma once

#include <memory>

namespace vsm::test {

template<typename T>
[[nodiscard]] T&& optimization_barrier(T&& value) noexcept
{
	auto const volatile p = std::addressof(value);
	return static_cast<T&&>(*p);
}

} // namespace vsm::test
