//----------------------------------------------------------------------------
/// \file  lockfree_queue.hpp
//----------------------------------------------------------------------------
/// \brief Lock-free multi-producer multi-consumer queue used by async_queue.
///
/// Wraps the vendored `moodycamel::ConcurrentQueue` (third_party/concurrentqueue)
/// with the interface `async_queue` needs: push, pop, and an approximate empty
/// check. Block allocations made by the queue are routed through the eixx
/// allocator type `Alloc`. The traits are static, so each block is allocated
/// with a default-constructed `Alloc`; stateful allocators are not supported.
//----------------------------------------------------------------------------
/*
***** BEGIN LICENSE BLOCK *****

Copyright 2010 Serge Aleynikov <saleyn at gmail dot com>

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

***** END LICENSE BLOCK *****
*/
#pragma once

#include <concurrentqueue/concurrentqueue.h>
#include <cstddef>
#include <cstring>
#include <memory>
#include <new>
#include <utility>

namespace eixx {
namespace util {

//----------------------------------------------------------------------------
// Traits: block memory comes from Alloc. Each block is prefixed with a header
// holding its size, so free() can return it to the allocator.
//----------------------------------------------------------------------------
template <typename Alloc>
struct lockfree_queue_traits : public moodycamel::ConcurrentQueueDefaultTraits
{
  using rebind_alloc =
    typename std::allocator_traits<Alloc>::template rebind_alloc<char>;

  static constexpr std::size_t s_header = alignof(std::max_align_t);

  // Returns nullptr when memory is unavailable, which moodycamel reports as a
  // failed enqueue. An exception from Alloc is converted to nullptr as well.
  static void* malloc(std::size_t a_size)
  {
    static_assert(sizeof(std::size_t) <= s_header);
    rebind_alloc l_alloc;
    char* l_p = nullptr;
    try
    {
      l_p = std::allocator_traits<rebind_alloc>::allocate(
        l_alloc, a_size + s_header);
    }
    catch (const std::bad_alloc&)
    {
      return nullptr;
    }
    if (!l_p)
      return nullptr;
    std::memcpy(l_p, &a_size, sizeof(a_size));
    return l_p + s_header;
  }

  static void free(void* a_ptr)
  {
    if (!a_ptr)
      return;
    char* l_p = static_cast<char*>(a_ptr) - s_header;
    std::size_t l_size;
    std::memcpy(&l_size, l_p, sizeof(l_size));
    rebind_alloc l_alloc;
    std::allocator_traits<rebind_alloc>::deallocate(
      l_alloc, l_p, l_size + s_header);
  }
};

//----------------------------------------------------------------------------
// Queue wrapper.
//----------------------------------------------------------------------------
template <typename T, typename Alloc = std::allocator<char>>
class lockfree_queue
{
public:
  using queue_type =
    moodycamel::ConcurrentQueue<T, lockfree_queue_traits<Alloc>>;

  lockfree_queue() = default;

  /// Returns false if the element could not be enqueued (allocation failed).
  bool push(const T& a_value)
  {
    return m_queue.enqueue(a_value);
  }

  bool push(T&& a_value)
  {
    return m_queue.enqueue(std::move(a_value));
  }

  /// Dequeues one element into a_value. Returns false if the queue was empty.
  bool pop(T& a_value)
  {
    return m_queue.try_dequeue(a_value);
  }

  /// Dequeues up to a_max elements into a_out, in queue order. Returns the
  /// number dequeued.
  std::size_t pop_bulk(T* a_out, std::size_t a_max)
  {
    return m_queue.try_dequeue_bulk(a_out, a_max);
  }

  /// Approximate: may report non-empty or empty briefly around concurrent
  /// operations. async_queue uses it only to decide whether to reschedule.
  bool empty() const
  {
    return m_queue.size_approx() == 0;
  }

private:
  queue_type m_queue;
};

} // namespace util
} // namespace eixx
