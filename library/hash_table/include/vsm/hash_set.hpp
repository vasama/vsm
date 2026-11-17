#pragma once

#include <vsm/concepts.hpp>
#include <vsm/detail/hash_table.hpp>
#include <vsm/key_value_pair.hpp>
#include <vsm/standard/stdexcept.hpp>

#include <memory>
#include <new>
#include <type_traits>

namespace vsm {

template<non_cvref HashTableBase>
class new_basic_hash_set_base : public HashTableBase
{
public:
	using key_type              = typename HashTableBase::key_type;

	using HashTableBase::HashTableBase;


	[[nodiscard]] typename HashTableBase::single_iterator find(key_type const& key)
		requires std::is_trivially_copyable_v<key_type>
	{
		return HashTableBase::find(key);
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] typename HashTableBase::single_iterator find(K const& key)
	{
		return HashTableBase::find(key);
	}

	[[nodiscard]] typename HashTableBase::const_single_iterator find(key_type const& key) const
		requires std::is_trivially_copyable_v<key_type>
	{
		return HashTableBase::find(key);
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] typename HashTableBase::const_single_iterator find(K const& key) const
	{
		return HashTableBase::find(key);
	}

	[[nodiscard]] typename HashTableBase::value_type* find_ptr(key_type const& key)
		requires std::is_trivially_copyable_v<key_type>
	{
		auto const it = HashTableBase::find(key);
		return it != HashTableBase::end() ? &*it : nullptr;
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] typename HashTableBase::value_type* find_ptr(K const& key)
	{
		auto const it = HashTableBase::find(key);
		return it != HashTableBase::end() ? &*it : nullptr;
	}

	[[nodiscard]] typename HashTableBase::value_type const* find_ptr(key_type const& key) const
		requires std::is_trivially_copyable_v<key_type>
	{
		auto const it = HashTableBase::find(key);
		return it != HashTableBase::end() ? &*it : nullptr;
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] typename HashTableBase::value_type const* find_ptr(K const& key) const
	{
		auto const it = HashTableBase::find(key);
		return it != HashTableBase::end() ? &*it : nullptr;
	}

	[[nodiscard]] size_t count(key_type const& key) const
		requires std::is_trivially_copyable_v<key_type>
	{
		return HashTableBase::find(key) != HashTableBase::end();
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] size_t count(K const& key) const
	{
		return HashTableBase::find(key) != HashTableBase::end();
	}

	[[nodiscard]] bool contains(key_type const& key) const
		requires std::is_trivially_copyable_v<key_type>
	{
		return HashTableBase::find(key) != HashTableBase::end();
	}

	template<detail::hash_table_key<HashTableBase> K>
	[[nodiscard]] bool contains(K const& key) const
	{
		return HashTableBase::find(key) != HashTableBase::end();
	}


	typename HashTableBase::insert_result insert(key_type&& key)
		requires std::is_trivially_copyable_v<key_type>
	{
		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(key));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_move(key));
		}

		return r;
	}

	template<detail::hash_table_key<HashTableBase> K>
		requires std::constructible_from<typename HashTableBase::value_type, K>
	typename HashTableBase::insert_result insert(K&& key)
	{
		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(key));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_forward(key));
		}

		return r;
	}

	typename HashTableBase::insert_result insert_or_assign(key_type&& key)
		requires std::is_trivially_copyable_v<key_type>
	{
		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(key));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_move(key));
		}
		else
		{
			*r.iterator = vsm_move(key);
		}

		return r;
	}

	template<detail::hash_table_key<HashTableBase> K>
		requires
			std::constructible_from<typename HashTableBase::value_type, K> &&
			std::assignable_from<typename HashTableBase::value_type&, K>
	typename HashTableBase::insert_result insert_or_assign(K&& key)
	{
		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(key));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_forward(key));
		}
		else
		{
			*r.iterator = vsm_forward(key);
		}

		return r;
	}

	template<typename... Args>
		requires std::constructible_from<typename HashTableBase::value_type, Args...>
	typename HashTableBase::insert_result emplace(Args&&... args)
	{
		typename HashTableBase::value_type new_element(vsm_forward(args)...);

		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(new_element));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_move(new_element));
		}

		return r;
	}

	template<typename... Args>
	typename HashTableBase::insert_result emplace_or_assign(Args&&... args)
	{
		typename HashTableBase::value_type new_element(vsm_forward(args)...);

		auto const r = HashTableBase::insert_uninitialized(vsm_as_const(new_element));

		if (r.inserted)
		{
			::new (std::to_address(r.iterator)) typename HashTableBase::value_type(
				vsm_move(new_element));
		}
		else
		{
			*r.iterator = vsm_move(new_element);
		}

		return r;
	}

	size_t erase(key_type const& key)
		requires std::is_trivially_copyable_v<key_type>
	{
		return HashTableBase::erase(key);
	}

	template<detail::hash_table_key<HashTableBase> K>
	size_t erase(K const& key)
	{
		return HashTableBase::erase(key);
	}

	template<detail::hash_table_iterator<HashTableBase> Iterator>
	void erase(Iterator const iterator)
	{
		HashTableBase::erase(typename HashTableBase::const_single_iterator(iterator));
	}


	[[nodiscard]] auto vsm_always_inline cbegin() const
	{
		return HashTableBase::begin();
	}

	[[nodiscard]] auto vsm_always_inline cend() const
	{
		return HashTableBase::end();
	}
};

} // namespace vsm
