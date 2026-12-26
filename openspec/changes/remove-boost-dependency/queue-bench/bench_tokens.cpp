// Implicit vs explicit (token) vs bulk dequeue on moodycamel::ConcurrentQueue.
#include <eixx/util/lockfree_queue.hpp>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

using Q = moodycamel::ConcurrentQueue<int, eixx::util::lockfree_queue_traits<std::allocator<char>>>;

template <typename Produce, typename Consume>
double run(int producers, long per_producer, Produce produce, Consume consume)
{
  Q q;
  long total = producers * per_producer;
  auto t0 = std::chrono::steady_clock::now();
  std::vector<std::thread> ps;
  for (int p = 0; p < producers; ++p)
    ps.emplace_back([&, p] { produce(q, per_producer, p); });
  consume(q, total);
  for (auto& t : ps) t.join();
  double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  return total / s / 1e6;
}

int main()
{
  const long n = 2000000;
  auto implicit_prod = [](Q& q, long m, int) {
    for (long i = 0; i < m; ++i) while (!q.enqueue(static_cast<int>(i))) {}
  };
  auto explicit_prod = [](Q& q, long m, int) {
    moodycamel::ProducerToken t(q);
    for (long i = 0; i < m; ++i) while (!q.enqueue(t, static_cast<int>(i))) {}
  };
  auto single_cons = [](Q& q, long total) {
    int v; long got = 0;
    while (got < total) if (q.try_dequeue(v)) ++got;
  };
  auto token_cons = [](Q& q, long total) {
    moodycamel::ConsumerToken t(q);
    int v; long got = 0;
    while (got < total) if (q.try_dequeue(t, v)) ++got;
  };
  auto bulk_cons = [](Q& q, long total) {
    int buf[16]; long got = 0;
    while (got < total) got += static_cast<long>(q.try_dequeue_bulk(buf, 16));
  };
  for (int prod : {1, 4}) {
    for (int rep = 0; rep < 2; ++rep) {
      std::printf("producers=%d rep=%d implicit=%.2f explicit_prod+token_cons=%.2f explicit_prod+bulk=%.2f implicit+bulk=%.2f Mops/s\n",
        prod, rep,
        run(prod, n / prod, implicit_prod, single_cons),
        run(prod, n / prod, explicit_prod, token_cons),
        run(prod, n / prod, explicit_prod, bulk_cons),
        run(prod, n / prod, implicit_prod, bulk_cons));
    }
  }
}
