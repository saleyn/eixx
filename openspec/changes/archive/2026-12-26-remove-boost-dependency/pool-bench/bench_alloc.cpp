// Allocator churn: Boost fast_pool_allocator vs eixx::pmr_pool_allocator.
// Usage: bench_alloc <boost_st|boost_mt|pmr_st|pmr_mt> <iterations>
#include <boost/pool/pool_alloc.hpp>
#include <boost/pool/detail/mutex.hpp>
#include <eixx/alloc_pmr.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

template <typename A>
unsigned long churn(long iters)
{
  A a;
  const int slots = 4096;
  std::vector<char*> live(slots, nullptr);
  std::vector<std::size_t> sz(slots, 0);
  unsigned long sum = 0;
  for (long i = 0; i < iters; ++i) {
    int s = static_cast<int>((i * 2654435761u) % slots);
    if (live[s]) {
      a.deallocate(live[s], sz[s]);
    }
    sz[s] = 8 + static_cast<std::size_t>((i * 97) % 240);
    live[s] = a.allocate(sz[s]);
    live[s][0] = static_cast<char>(i);
    sum += static_cast<unsigned char>(live[s][0]);
  }
  for (int s = 0; s < slots; ++s)
    if (live[s]) a.deallocate(live[s], sz[s]);
  return sum;
}

int main(int argc, char** argv)
{
  if (argc < 3) return 2;
  long n = std::atol(argv[2]);
  unsigned long r = 0;
  if (!std::strcmp(argv[1], "boost_st"))
    r = churn<boost::fast_pool_allocator<char,
          boost::default_user_allocator_new_delete,
          boost::details::pool::null_mutex>>(n);
  else if (!std::strcmp(argv[1], "boost_mt"))
    r = churn<boost::fast_pool_allocator<char>>(n);
  else if (!std::strcmp(argv[1], "pmr_st"))
    r = churn<eixx::pmr_pool_allocator<char, false>>(n);
  else if (!std::strcmp(argv[1], "pmr_mt"))
    r = churn<eixx::pmr_pool_allocator<char, true>>(n);
  std::printf("%s checksum=%lu\n", argv[1], r);
  return 0;
}
