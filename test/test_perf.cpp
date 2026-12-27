/*
***** BEGIN LICENSE BLOCK *****

Copyright 2026 Serge Aleynikov <saleyn at gmail dot com>

Licensed under the Apache License, Version 2.0 (the "License"); you may not use
this file except in compliance with the License. You may obtain a copy of the
License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed
under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
CONDITIONS OF ANY KIND, either express or implied. See the License for the
specific language governing permissions and limitations under the License.

***** END LICENSE BLOCK *****
*/
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <eixx/alloc_std.hpp>
//#include "test_alloc.hpp"   // Uses the former Boost pool allocator, which does much worse
#include <eixx/eixx.hpp>
#include <stdio.h>

using namespace eixx;

int iterations=1000000;
size_t g_size = 0;
// Wall-clock timer on std::chrono, so the benchmark builds and runs the same on
// Linux, macOS, the BSDs, and Windows.
class timer {
  std::chrono::steady_clock::time_point m_start;
  void begin() { m_start = std::chrono::steady_clock::now(); }
public:
  timer() { begin(); }

  void restart() { begin(); }

  void sample(const char* title, bool restart = true, size_t out = 0) {
    double diff = std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - m_start).count();
    g_size += out;

    // out is used merely to trick the optimizer
    printf("%30s | latency: %5lldns, speed: %9lld/s%s", title,
           static_cast<long long>(1000000000.0*diff/iterations),
           diff > 0 ? static_cast<long long>((double)iterations / diff) : 0LL,
           out == 0 ? "\n" : " \n");
    if (restart)
      begin();
  }
};


int main(int argc, char* argv[]) {
    for(int i=1; i < argc-1 && argv[i][0] == '-' && argv[i][1] != '\0'; i++) {
        switch (argv[i][1]) {
            case 'i': iterations    = atoi(argv[i+1]); break;
        }
    }

    printf("%30d iterations\n", iterations);

    timer tot;
    timer t;

    size_t size = 0;
    int    failures = 0;
    for (int j=0; j < iterations; j++)
        { size += eterm(j).encode_size(); }
    t.sample("Integer", true, size);
    for (int j=0; j < iterations; j++)
        { size += eterm((double)j).encode_size(); }
    t.sample("Double", true, size);
    for (int j=0; j < iterations; j++)
        { size += eterm(j&1).encode_size(); }
    t.sample("Bool", true, size);
    for (int j=0; j < iterations; j++)
        { size += eterm("test").encode_size(); }
    t.sample("String", true, size);
    for (int j=0; j < iterations; j++)
        { size += atom("test").encode_size(); }
    t.sample("Atom1", true, size);
    {
        atom a("test");
        int k = 0;
        for (int j=0; j < iterations; j++)
            { atom t1("test"); if (t1==a) k++; size += eterm(t1).encode_size(); }
        t.sample("Atom2", true, size);
    }
    static const char* ss="This is a test string. This is a test string. This is a test string.";
    for (int j=0; j < iterations; j++) {
        binary b(ss, sizeof(ss)); size += eterm(b).encode_size();
    }
    t.sample("Binary1", true, size);
    {
        binary b(ss, sizeof(ss));
        for (int j=0; j < iterations; j++) {
            eterm t1(b);
            size += t1.encode_size();
        }
        t.sample("Binary2", true, size);
    }

    eterm l[] = {
        eterm(10), eterm("atom_value"), eterm(true) };
    for (int j=0; j < iterations; j++)
        { tuple t1(l); size += eterm(t1).encode_size(); }
    t.sample("Tuple1", true, size);
    {
        tuple tup(l);
        for (int j=0; j < iterations; j++)
            { eterm et(tup); size += et.encode_size(); }
        t.sample("Tuple2", true, size);
    }
    for (int j=0; j < iterations; j++)
        { list t1(l); size += eterm(t1).encode_size(); }
    t.sample("List1", true, size);
    {
        list ll(l);
        for (int j=0; j < iterations; j++)
            { eterm et(ll); size += et.encode_size(); }
        t.sample("List2", true, size);
    }

    static const eterm s_md1 =
        eterm::format("{md, Xchg, Instr, [{q, [{BPx,BQty}], [{APx, AQty}]}]}");
    static const eterm s_md2 =
        eterm::format("{md, Xchg, Instr, [{q, L1, L2}]}");
    static const atom  am_Xchg ("Xchg");
    static const atom  am_Instr("Instr");
    static const atom  am_BPx  ("BPx");
    static const atom  am_AQty ("AQty");
    static const atom  am_APx  ("APx");
    static const atom  am_BQty ("BQty");
    static const atom  am_L1   ("L1");
    static const atom  am_L2   ("L2");
    atom   xchg ("CNX");
    atom   instr("EUR/USD");
    t.restart();
    {
        for (int j=0; j < iterations; j++) {
            auto x = s_md1.apply({{am_Xchg, xchg},  {am_Instr, instr},
                                  {am_BPx, 1.2345}, {am_BQty, 100000},
                                  {am_APx, 1.2355}, {am_AQty, 200000}});
            size += x.encode_size();
        }
        t.sample("Apply speed", true, size);
    }
    {
        for (int j=0; j < iterations; j++) {
            auto x = s_md2.apply({{am_Xchg, xchg},  {am_Instr, instr},
                                  {am_L1, list::make(tuple::make(1.2345, 100000))},
                                  {am_L2, list::make(tuple::make(1.2355, 200000))}});
            size += x.encode_size();
        }
        t.sample("Apply/Create speed", true, size);
    }
    atom am_md("md");
    atom am_q ("q");
    {
        iterations /= 10;
        for (int j=0, e = iterations; j < e; j++) {
            auto x = tuple::make(am_md, xchg, instr,
                        list::make(tuple::make(am_q,
                                    list::make(tuple::make(1.2345, 100000)),
                                    list::make(tuple::make(1.2355, 200000)))));
            size += x.encode_size();
        }
        t.sample("Nested lists/tuples (1) speed", true, size);
        iterations *= 10;
    }

    {
        iterations /= 10;
        for (int j=0, e = iterations; j < e; j++) {
            auto x = tuple{am_md, xchg, instr,
                        list{tuple{am_q,
                                   list{tuple{1.2345, 100000}},
                                   list{tuple{1.2355, 200000}}}}};
            size += x.encode_size();
        }
        t.sample("Nested lists/tuples (2) speed", true, size);
        iterations *= 10;
    }

    {
        static const eterm s_pattern = eterm::format("V");
        static atom  am_var("V");
        if (!s_pattern.match(12345)) {
            ++failures;
            std::cerr << "Expected match failed at line " << __LINE__ << std::endl;
        }

        iterations /= 10;
        for (int j=0, e = iterations; j < e; j++) {
            varbind binding;
            if (s_pattern.match(12345, &binding))
                size++;
        }
        t.sample("Simple pattern match (1)", true, size);
        iterations *= 10;
    }

    {
        static const eterm s_pattern = eterm::format("{error, [{abc, V}]}");
        static const eterm s_term    = eterm::format("{error, [{abc, \"ok\"}]}");
        static atom  am_var("V");
        if (!s_term.match(s_pattern)) {
            ++failures;
            std::cerr << "Expected match failed at line " << __LINE__ << std::endl;
        }

        iterations /= 10;
        for (int j=0, e = iterations; j < e; j++) {
            varbind binding;
            if (s_term.match(s_pattern, &binding))
                size++;
        }
        t.sample("Nested pattern match (2)", true, size);
        iterations *= 10;
    }

    if (g_size == 0) {
        ++failures;
        std::cerr << "No iterations performed!" << std::endl;
    }

    // Non-zero exit status when a correctness check fails, so ctest sees it.
    return failures ? 1 : 0;
}

