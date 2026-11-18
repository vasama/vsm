#pragma once

#include <vsm/assert.h>
#include <vsm/atomic.hpp>
#include <vsm/intrusive/forward_list.hpp>

namespace vsm::intrusive {
namespace detail {

struct _mpscq
{
	using hook = _flist::hook;

	struct hook_pair
	{
		hook* head;
		hook* tail;
	};

	atomic<hook_pair> m_atom = hook_pair{ nullptr, nullptr };

	bool push_one(hook* node);
	bool push_all_lifo(hook* head, hook* tail);
	bool push_all_fifo(hook* head, hook* tail);
	hook_pair pop_all_lifo();
	hook_pair pop_all_fifo();
};

} // namespace detail

template<typename Tag>
using basic_mpsc_queue_link = basic_forward_list_link<Tag>;

using mpsc_queue_link = basic_mpsc_queue_link<void>;

template<typename T>
class mpsc_queue : detail::_mpscq
{
public:
	using element_type = detail::element_t<T>;
	using tag_type = detail::tag_t<T>;


	mpsc_queue() = default;

	mpsc_queue(mpsc_queue const&) = delete;
	mpsc_queue& operator=(mpsc_queue const&) = delete;


	/// @brief Push an element at the end of the queue.
	/// @returns True if the queue was previously empty.
	/// @pre @p element is not null.
	bool push_back(element_type& element)
	{
		return _mpscq::push_one(detail::linker::construct<hook, tag_type>(std::addressof(element)));
	}

	/// @brief Splice a list of elements at the end of the queue.
	/// @returns True if the list was not empty and the queue was previously empty.
	bool splice_back(forward_list<T>&& list)
	{
		if (list.empty())
		{
			return false;
		}

		hook* const head = list.m_root.next;
		hook* const tail = list.m_tail;
		list.clear();

		return _mpscq::push_all_fifo(head, tail);
	}

	/// @brief Splice a list of elements at the end of the queue in reverse order.
	/// @returns True if the list was not empty and the queue was previously empty.
	bool splice_back_reversed(forward_list<T>&& list)
	{
		if (list.empty())
		{
			return false;
		}

		hook* const head = list.m_root.next;
		hook* const tail = list.m_tail;
		list.clear();

		return _mpscq::push_all_lifo(head, tail);
	}

	[[nodiscard]] forward_list<T> pop_all()
	{
		auto const pair = _mpscq::pop_all_fifo();
		return forward_list<T>(pair.head, pair.tail);
	}

	[[nodiscard]] forward_list<T> pop_all_reversed()
	{
		auto const pair = _mpscq::pop_all_lifo();
		return forward_list<T>(pair.head, pair.tail);
	}
};

} // namespace vsm::intrusive
