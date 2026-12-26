//----------------------------------------------------------------------------
/// \file  test_lockfree_queue.cpp
//----------------------------------------------------------------------------
/// \brief Test cases for lockfree_queue and its allocator traits.
//----------------------------------------------------------------------------
// Copyright (c) 2010 Serge Aleynikov <saleyn@gmail.com>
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


#include <cstddef>
#include <cstdlib>
#include <catch2/catch_test_macros.hpp>
#include <eixx/util/lockfree_queue.hpp>

using namespace eixx::util;

//----------------------------------------------------------------------------
// Allocator that counts allocate and deallocate calls.
//----------------------------------------------------------------------------
template <typename T>
struct counting_alloc
{
  using value_type = T;

  static inline std::size_t s_allocs = 0;
  static inline std::size_t s_frees  = 0;

  counting_alloc() = default;

  template <typename U>
  counting_alloc(const counting_alloc<U>&) {}

  T* allocate(std::size_t a_n)
  {
    ++s_allocs;
    return static_cast<T*>(std::malloc(a_n * sizeof(T)));
  }

  void deallocate(T* a_p, std::size_t)
  {
    ++s_frees;
    std::free(a_p);
  }

  bool operator==(const counting_alloc&) const { return true; }
  bool operator!=(const counting_alloc&) const { return false; }
};

//----------------------------------------------------------------------------
// Allocator that fails while s_budget is zero, to test allocation failure.
//----------------------------------------------------------------------------
template <typename T>
struct failing_alloc
{
  using value_type = T;

  static inline std::size_t s_budget = 0;

  failing_alloc() = default;

  template <typename U>
  failing_alloc(const failing_alloc<U>&) {}

  T* allocate(std::size_t a_n)
  {
    if (s_budget == 0)
      return nullptr;
    --s_budget;
    return static_cast<T*>(std::malloc(a_n * sizeof(T)));
  }

  void deallocate(T* a_p, std::size_t)
  {
    std::free(a_p);
  }

  bool operator==(const failing_alloc&) const { return true; }
  bool operator!=(const failing_alloc&) const { return false; }
};

TEST_CASE("test_lockfree_queue_push_fails_without_memory")
{
  failing_alloc<char>::s_budget = 0;
  lockfree_queue<int, failing_alloc<char>> q;

  // With no memory, push reports failure instead of throwing or crashing.
  CHECK(!q.push(1));
  CHECK(q.empty());

  // Once memory is available again, the queue works.
  failing_alloc<char>::s_budget = 1000;
  REQUIRE(q.push(2));
  int v = -1;
  REQUIRE(q.pop(v));
  CHECK((v) == (2));
}

TEST_CASE("test_lockfree_queue_fifo")
{
  lockfree_queue<int> q;
  for (int i = 0; i < 1000; ++i)
    REQUIRE(q.push(i));

  CHECK(!q.empty());

  int v = -1;
  for (int i = 0; i < 1000; ++i) {
    REQUIRE(q.pop(v));
    REQUIRE((v) == (i));
  }

  CHECK(!q.pop(v));
  CHECK(q.empty());
}

TEST_CASE("test_lockfree_queue_block_allocations_use_alloc")
{
  counting_alloc<char>::s_allocs = 0;
  counting_alloc<char>::s_frees  = 0;

  {
    lockfree_queue<int, counting_alloc<char>> q;
    for (int i = 0; i < 10000; ++i)
      REQUIRE(q.push(i));

    CHECK((counting_alloc<char>::s_allocs) > (0u));

    int v = 0;
    for (int i = 0; i < 10000; ++i) {
      REQUIRE(q.pop(v));
      REQUIRE((v) == (i));
    }
  }

  // Every block the queue allocated was returned through Alloc on destruction.
  CHECK((counting_alloc<char>::s_allocs) == (counting_alloc<char>::s_frees));
}
