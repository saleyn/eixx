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

#include <eixx/marshal/defaults.hpp>

#include <mutex>

namespace eixx {
namespace detail {

struct null_mutex {
     void lock()            {}
     void unlock() noexcept {}
     bool try_lock()        { return true; }
};

template <typename Mutex> struct lock_guard: public std::lock_guard<Mutex> {
    lock_guard(Mutex& a_m) : std::lock_guard<Mutex>(a_m) {}
};
  #ifdef EIXX_NULL_MUTEX
  typedef null_mutex                  mutex;
  typedef null_mutex                  recursive_mutex;
  template <typename Mutex> struct lock_guard: public std::lock_guard<Mutex> {
      lock_guard(Mutex& a_m) : std::lock_guard<Mutex>(a_m) {}
  };
  #else
  typedef std::mutex                  mutex;
  typedef std::recursive_mutex        recursive_mutex;
  #endif

} // namespace detail
} // namespace eixx
