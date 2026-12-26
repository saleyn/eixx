//----------------------------------------------------------------------------
/// \file  alloc_pmr.hpp
//----------------------------------------------------------------------------
/// \brief Pool allocator built on std::pmr pool resources.
///
/// Replaces the former fast_pool_allocator in alloc_pool.hpp and
/// alloc_pool_st.hpp. All instances of one pmr_pool_allocator<T, Sync> share
/// one static pool resource, the same as Boost's singleton pool. Sync selects
/// std::pmr::synchronized_pool_resource (true) or
/// std::pmr::unsynchronized_pool_resource (false).
///
/// Memory held by the pool is released when the program exits. Objects still
/// alive at that point must not be destroyed by their own static destructors,
/// because deallocating them afterwards is undefined behavior.
//----------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <memory_resource>
#include <type_traits>

namespace eixx {

namespace detail {

inline std::pmr::synchronized_pool_resource& sync_pool_resource()
{
  static std::pmr::synchronized_pool_resource s_pool;
  return s_pool;
}

inline std::pmr::unsynchronized_pool_resource& unsync_pool_resource()
{
  static std::pmr::unsynchronized_pool_resource s_pool;
  return s_pool;
}

} // namespace detail

//----------------------------------------------------------------------------
// Allocator. Stateless and trivially copyable, so it compares equal across
// instances and rebinds through std::allocator_traits.
//----------------------------------------------------------------------------
template <typename T, bool Sync>
class pmr_pool_allocator
{
public:
  using value_type      = T;
  using is_always_equal = std::true_type;

  // Explicit rebind: the bool parameter stops allocator_traits from rebinding
  // automatically.
  template <typename U>
  struct rebind { using other = pmr_pool_allocator<U, Sync>; };

  pmr_pool_allocator() noexcept = default;

  template <typename U>
  pmr_pool_allocator(const pmr_pool_allocator<U, Sync>&) noexcept {}

  T* allocate(std::size_t a_n)
  {
    return static_cast<T*>(resource().allocate(a_n * sizeof(T), alignof(T)));
  }

  void deallocate(T* a_p, std::size_t a_n) noexcept
  {
    resource().deallocate(a_p, a_n * sizeof(T), alignof(T));
  }

  template <typename U>
  bool operator==(const pmr_pool_allocator<U, Sync>&) const noexcept
  {
    return true;
  }

  template <typename U>
  bool operator!=(const pmr_pool_allocator<U, Sync>&) const noexcept
  {
    return false;
  }

private:
  static std::pmr::memory_resource& resource()
  {
    if constexpr (Sync)
      return detail::sync_pool_resource();
    else
      return detail::unsync_pool_resource();
  }
};

} // namespace eixx
