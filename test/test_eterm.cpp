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

#include <catch2/catch_test_macros.hpp>
#include "test_alloc.hpp"
#include <eixx/eixx.hpp>
#include <set>
#include <ei.h>

using namespace eixx;

TEST_CASE("test_type")
{
  {
    eterm t(10);
    CHECK((10) == (t.get<int>()));
    CHECK((10) == (t.get<long>()));
    CHECK((10) == (t.get<size_t>()));
    CHECK((10) == (t.get<char>()));
    CHECK((10) == (t.get<uint8_t>()));
    CHECK((10) == (t.get<short>()));
    CHECK_THROWS_AS(t.get<double>(), err_wrong_type);
  }
  {
    eterm t(10.0);
    CHECK((10.0) == (t.get<double>()));
    CHECK_THROWS_AS(t.get<int>(), err_wrong_type);
  }
  {
    eterm t(true);
    CHECK((true) == (t.get<bool>()));
    CHECK_THROWS_AS(t.get<int>(), err_wrong_type);
  }
  {
    eterm t("ABC");
    CHECK((t.get<std::string>()) == ("ABC"));
    CHECK_THROWS_AS(t.get<int>(), err_wrong_type);
  }
}

TEST_CASE("test_atomable")
{
	util::atom_table t(10);
	CHECK((0) == (t.lookup(std::string())));
	CHECK((0) == (t.lookup("")));
	auto n = t.lookup("abc");
	CHECK(0 < n);
	CHECK(0 < t.lookup("aaaaa"));
	CHECK((n) == (t.lookup("abc")));
}

TEST_CASE("test_atom")
{
    {
        EIXX_DECL_ATOM(temp);
        CHECK((am_temp) == ("temp"));

        EIXX_DECL_ATOM_VAR(am_temp2, "temp2");
        CHECK((am_temp2) == ("temp2"));
    }
    {
        auto p = util::atom_table().try_lookup("temp3");
        CHECK((false) == (p.first));
        CHECK((1) == (p.second));
        auto s = std::string(MAXATOMLEN+1, 'X');
        p = util::atom_table().try_lookup(s);
        CHECK((false) == (p.first));
        CHECK((2) == (p.second));
        p = util::atom_table().try_lookup("");
        CHECK((true) == (p.first));
        CHECK((0) == (p.second));

        CHECK_THROWS_AS(atom("temp3", true), err_atom_not_found);
        auto a = atom("temp3", false);
        CHECK((a) == ("temp3"));
    }
    {
        atom a("");
        CHECK((0) == (a.index()));
        CHECK((atom()) == (a));
    }
    {
        atom et1("Abc");
        CHECK(et1.index() > 0);
        atom et2("aBc");
        CHECK((et1) != (et2));
        atom et3("Abc");
        CHECK((et1) == (et3));
        CHECK((et1.index()) == (et3.index()));
    }

    {
        const uint8_t buf[] = {ERL_ATOM_UTF8_EXT,0,3,97,98,99};
        uintptr_t i = 0;
        atom atom((const char*)buf, i, sizeof(buf));
        CHECK((6) == (i));
        CHECK((atom) == ("abc"));
        CHECK((std::string("abc")) == (atom.c_str()));
        CHECK((atom.c_str()) == (std::string("abc")));
        eterm et1(atom);
        CHECK((std::string("abc")) == (et1.to_string()));
        eterm et2(marshal::atom("Abc"));
        CHECK((et2.to_string()) == ("'Abc'"));

        CHECK((et1.to_string(1)) == ("a"));
    }
}

TEST_CASE("test_bool")
{
    allocator_t alloc;
    {
        int n;
        eterm et(true);
        CHECK(et.initialized());
        CHECK((BOOL) == (et.type()));
        // Since the encode_size() functions for bool and double don't call
        // ei's implementation but have hard-coded values inlined for efficiency,
        // test that our assumption of the return matches the return of the
        // corresponding ei's implementation:
        CHECK((6) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(true)));
        CHECK((7) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(false)));
        CHECK((9) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(0.0)));
        n = 0;
        CHECK((0) == (ei_encode_boolean(NULL, &n, true)));
        CHECK((n) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(true)));
        n = 0;
        CHECK((0) == (ei_encode_boolean(NULL, &n, false)));
        CHECK((n) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(false)));
        n = 0;
        CHECK((0) == (ei_encode_double(NULL, &n, 0.0)));
        CHECK((n) == (marshal::visit_eterm_encode_size_calc<allocator_t>()(0.0)));
    }

    {
        const uint8_t buf[] = {ERL_ATOM_UTF8_EXT,0,4,116,114,117,101};
        uintptr_t i = 0;
        eterm t((const char*)buf, i, sizeof(buf), alloc);
        CHECK((true) == (t.to_bool()));
        CHECK((std::string("true")) == (t.to_string()));
    }
    {
        const uint8_t buf[] = {ERL_ATOM_UTF8_EXT,0,5,102,97,108,115,101};
        uintptr_t i = 0;
        eterm t((const char*)buf, i, sizeof(buf), alloc);
        CHECK((sizeof(buf)) == ((size_t)i));
        CHECK((false) == (t.to_bool()));
        CHECK((std::string("false")) == (t.to_string()));
    }
}

TEST_CASE("test_binary")
{
    allocator_t alloc;
    { binary et("Abc", 3, alloc); }
    { binary et("Abc", 3); }
    { binary et("Abc", 3, alloc); }
    {
        binary et{1,2,109};
        CHECK((3u) == (et.size()));
        CHECK((eterm(et).to_string()) == ("<<1,2,109>>"));
        CHECK((eterm(binary({}, alloc)).to_string()) == ("<<>>"));
    }

    {
        const uint8_t buf[] = {ERL_BINARY_EXT,0,0,0,3,97,98,99};
        uintptr_t i = 0;
        binary term1((const char*)buf, i, sizeof(buf), alloc);
        i = 0;
        binary term2((const char*)buf, i, sizeof(buf), alloc);
        CHECK((term1) == (term2));
        eterm et(term1);
        CHECK(("<<\"abc\">>") == (et.to_string()));
    }
}

TEST_CASE("test_list")
{
    allocator_t alloc;
    { list et; }
    { list et(10); }
    { list et(10, alloc); }
    {
        eterm l[] = { 
            eterm(atom("abc")),
            eterm(atom("efg"))
        };
        eterm et = list(l);
        CHECK(et.initialized());
    }
    {
        list l{1, 2, 3, "abc", 2.0, atom("efg")};
        eterm et = l;
        CHECK((6) == (l.length()));
        CHECK(et.initialized());
    }
    {
        eterm items[] = { 
            eterm(atom("abc")),
            eterm(atom("efg"))
        };
        list l(2, alloc);
        l.push_back(items[0]);
        l.push_back(items[1]);
        CHECK(!l.initialized());
        l.close();
        CHECK(l.initialized());
        CHECK((2u) == (l.length()));
        eterm et(l);
        CHECK((2u) == (et.to_list().length()));
    }
    {
        eterm items[] = { eterm(atom("abc")), eterm(atom("efg")) };
        list l(items, alloc);
        CHECK(l.initialized());
        CHECK((2u) == (l.length()));
        list::iterator it = l.begin();
        CHECK(((++it)->to_string()) == ("efg"));
        eterm et(l);
        CHECK((et.to_string()) == ("[abc,efg]"));
    }
    {
        eterm items[] = { 
            eterm(1),
            eterm(2),
            eterm(3)
        };
        list et(items, alloc);
        CHECK((3u) == (et.length()));

        const list& cp1 = et.tail(0);
        CHECK((2u) == (cp1.length()));
        list::const_iterator it = cp1.begin();
        CHECK((LONG) == (it->type()));
        CHECK((2) == ((it++)->to_long()));
        CHECK((LONG) == (it->type()));
        CHECK((3) == ((it++)->to_long()));
        CHECK(cp1.end() == it);
    }
}

TEST_CASE("test_list3")
{
    allocator_t alloc;
    {
        list t = list::make(1, alloc);
        CHECK((1ul) == (t.length()));
        CHECK((1l) == (t.nth(0).to_long()));
    }
    {
        const list& t = list::make(1, 2, alloc);
        CHECK((2ul) == (t.length()));
        CHECK((1) == (t.nth(0).to_long()));
        CHECK((2) == (t.nth(1).to_long()));
    }
    {
        const list& t = list::make(1,2,3, alloc);
        CHECK((3ul) == (t.length()));
        CHECK((1) == (t.nth(0).to_long()));
        CHECK((2) == (t.nth(1).to_long()));
        CHECK((3) == (t.nth(2).to_long()));
    }
    {
        const list& t = list::make(1,2,3,4, alloc);
        CHECK((4ul) == (t.length()));
        CHECK((1) == (t.nth(0).to_long()));
        CHECK((2) == (t.nth(1).to_long()));
        CHECK((3) == (t.nth(2).to_long()));
        CHECK((4) == (t.nth(3).to_long()));
    }
    {
        const list& t = list::make(1,2,3,4,5, alloc);
        CHECK((5ul) == (t.length()));
        CHECK((1) == (t.nth(0).to_long()));
        CHECK((2) == (t.nth(1).to_long()));
        CHECK((3) == (t.nth(2).to_long()));
        CHECK((4) == (t.nth(3).to_long()));
        CHECK((5) == (t.nth(4).to_long()));
    }
    {
        const list& t = list::make(1,2,3,4,5,6, alloc);
        CHECK((6ul) == (t.length()));
        CHECK((1) == (t.nth(0).to_long()));
        CHECK((2) == (t.nth(1).to_long()));
        CHECK((3) == (t.nth(2).to_long()));
        CHECK((4) == (t.nth(3).to_long()));
        CHECK((5) == (t.nth(4).to_long()));
        CHECK((6) == (t.nth(5).to_long()));
    }
}

TEST_CASE("test_list4")
{
    list l;
    for (int i=0; i<2; ++i)
        l.push_back(eterm(atom("abc")));
    l.close();
    CHECK((2u) == (l.length()));

    {
        list l1{tuple{am_ok, 10}, tuple{am_error, "abc"}};

        atom  opt;
        eterm val;

        for (auto& item : l1) {
            CHECK(item.to_pair(opt, val));
            if (opt == am_ok)
                CHECK((10) == (val.to_long()));
            else if (opt == am_error)
                CHECK((val.to_str()) == ("abc"));
            else
                CHECK(false);
        }

    }
}

TEST_CASE("test_double")
{
    allocator_t alloc;
    {
        eterm et1(10.0);
        CHECK((DOUBLE) == (et1.type()));
        CHECK(et1.initialized());
    }

    {
        const uint8_t buf[] = {ERL_FLOAT_EXT,49,46,48,48,48,48,48,48,48,
                               48,48,48,48,48,48,48,48,48,48,48,48,48,101,
                               43,48,48,0,0,0,0,0};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((32) == (i));
        CHECK((1.0) == (term.to_double()));
    }
    {
        const uint8_t buf[] = {NEW_FLOAT_EXT,63,240,0,0,0,0,0,0};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((9) == (i));
        CHECK((1.0) == (term.to_double()));
        CHECK((term.to_string()) == ("1.0"));
    }
    {
        eterm term(90.0);
        CHECK((term.to_string()) == ("90.0"));
    }
    {
        eterm term(900.0);
        CHECK((term.to_string()) == ("900.0"));
    }
    {
        eterm term(90.010000);
        CHECK((term.to_string()) == ("90.01"));
    }
}

TEST_CASE("test_long")
{
    allocator_t alloc;
    {
        eterm et(100l * 1024 * 1024 * 1024);
        CHECK((LONG) == (et.type()));
        CHECK((100l * 1024 * 1024 * 1024) == (et.to_long()));
    }
    {
        eterm et(1); 
        CHECK(et.initialized());
    }
    {
        const uint8_t buf[] = {ERL_INTEGER_EXT,7,91,205,21};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((5) == (i));
        CHECK((123456789) == (term.to_long()));
        CHECK((term.to_string()) == ("123456789"));
    }
    {
        const uint8_t buf[] = {ERL_SMALL_BIG_EXT,4,1,210,2,150,73};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((7) == (i));
        CHECK((-1234567890) == (term.to_long()));
        CHECK((term.to_string()) == ("-1234567890"));
    }
}

TEST_CASE("test_string")
{
    allocator_t alloc;
    {
        eterm et("Abc", alloc);
        CHECK(et.initialized());
        CHECK((STRING) == (et.type()));
    }

    {
        string s("a", alloc);
        std::string test("abcd");
        s = test;
        CHECK((s) == ("abcd"));
    }

    {
        const uint8_t buf[] = {ERL_STRING_EXT,0,3,97,98,99};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((6) == (i));
        CHECK((term.to_str()) == ("abc"));
        CHECK((term.to_str()) == ("abc"));
        CHECK((std::string("abc")) == (term.to_str()));
        CHECK((term.to_str()) == (std::string("abc")));
        CHECK((std::string("\"abc\"")) == (term.to_string()));
    }
}

TEST_CASE("test_pid")
{
    allocator_t alloc;
    {
        epid et("abc@fc12", 1, 2, 3, alloc);
        CHECK((atom("abc@fc12")) == (et.node()));
        CHECK((1) == (et.id()));
        CHECK((2) == (et.serial()));
        CHECK((3) == (et.creation()));

        et = epid("abc@fc12", 1, 2, 4, alloc);
        CHECK((4) == (et.creation()));

        eterm t(et);
        CHECK(t.initialized());
        CHECK((PID) == (t.type()));
        CHECK((t.to_string()) == ("#Pid<abc@fc12.1.2,4>"));
        config::display_creation(false);
        CHECK((t.to_string()) == ("#Pid<abc@fc12.1.2>"));
        config::display_creation(true);

        CHECK((eterm(epid("abc@fc12", 1, 2, 0, alloc)).to_string()) == ("#Pid<abc@fc12.1.2>"));
    }

    {
        epid p1("a@fc12", 1, 2, 3, alloc);
        epid p2("a@fc12", 1, 2, 3, alloc);
        CHECK((p1) == (p2));
        epid p3("a@fc", 1, 2, 3, alloc);
        CHECK((p1) != (p3));
        epid p4("a@fc12", 4, 2, 3, alloc);
        CHECK((p1) != (p4));
        epid p5("a@fc12", 1, 4, 3, alloc);
        CHECK((p1) != (p5));
        epid p6("a@fc12", 1, 2, 4, alloc);
        CHECK((p1) != (p6));
    }
}

TEST_CASE("test_map")
{
    allocator_t alloc;
    {
        map m00, m01;
        CHECK((m00) == (m01));

        map m{{1, 2.00}, {"abc", 10}};
        CHECK((2ul) == (m.size()));
        CHECK((2.00) == (m[1].to_double()));
        CHECK((10) == (m["abc"].to_long()));

        map m1{{1, 2.00}, {"abc", 10}};
        CHECK((m) == (m1));

        map m2{{1, 3.00}, {"abc", 10}};
        CHECK((m) < (m2));
    }
    {
        // #{1=>2, a => 3}
        const uint8_t buf[] = {ERL_MAP_EXT,0,0,0,2,97,1,97,2,100,0,1,97,97,3};
        uintptr_t i = 0;
        eterm term((const char*)buf, i, sizeof(buf), alloc);
        CHECK((15) == (i));
        CHECK(term.is_map());
        CHECK((2) == (term.to_map().size()));
        CHECK((2) == (term.to_map()[1].to_long()));
        CHECK((3) == (term.to_map()[atom("a")].to_long()));
    }
}

TEST_CASE("test_less_then")
{
    {
        std::set<atom>();
        std::set<binary>();
        std::set<list>();
        std::set<epid>();
        std::set<port>();
        std::set<ref>();
        std::set<string>();
        std::set<trace>();
        std::set<tuple>();
        std::set<map>();
    }

    {
        allocator_t alloc;
        std::set<epid> ss;

        epid et1("abc@fc12", 1, 2, 3, alloc);
        epid et2("abc@fc12", 1, 4, 3, alloc);

        ss.insert(et1);
        ss.insert(et2);
        ss.insert(et1);
        CHECK((2ul) == (ss.size()));
    }
}

TEST_CASE("test_port")
{
    allocator_t alloc;
    {
        port et("abc@fc12", 1, 2, alloc);
        CHECK((atom("abc@fc12")) == (et.node()));
        CHECK((1) == (et.id()));
        CHECK((2) == (et.creation()));
        eterm t(et);
        CHECK(t.initialized());
        CHECK((PORT) == (t.type()));
        CHECK((t.to_string()) == ("#Port<abc@fc12.1,2>"));
        config::display_creation(false);
        CHECK((t.to_string()) == ("#Port<abc@fc12.1>"));
        config::display_creation(true);
        CHECK((eterm(port("abc@fc12",1,0)).to_string()) == ("#Port<abc@fc12.1>"));
        port et1("abc@fc12", 1, 2, alloc);
        port et2("abc@fc12", 1, 0, alloc);
        CHECK((et1) == (et));
        CHECK((et1) != (et2));
    }

    {
        port p1("a@fc12", 1, 2, alloc);
        port p2("a@fc12", 1, 2);
        CHECK((p1) == (p2));
        port p3("a@fc", 1, 2, alloc);
        CHECK((p1) != (p3));
        port p4("a@fc12", 4, 2, alloc);
        CHECK((p1) != (p4));
        port p5("a@fc12", 1, 4, alloc);
        CHECK((p1) != (p5));
    }
}

TEST_CASE("test_ref")
{
    allocator_t alloc;
    {
        uint32_t ids[] = {5,6,7};
        ref et("abc@fc12", ids, 3, alloc);
        CHECK((atom("abc@fc12")) == (et.node()));
        CHECK((5u) == (et.id(0)));
        CHECK((6u) == (et.id(1)));
        CHECK((7u) == (et.id(2)));
        CHECK((3) == (et.creation()));

        ref et2("abc@fc12", ids, 3, alloc);
        CHECK((et) == (et2));

        et = ref("abc@fc12", ids, 4, alloc);
        CHECK((4) == (et.creation()));

        eterm t(et);
        CHECK(t.initialized());
        CHECK((REF) == (t.type()));
        CHECK((t.to_string()) == ("#Ref<abc@fc12.5.6.7,4>"));
        config::display_creation(false);
        CHECK((t.to_string()) == ("#Ref<abc@fc12.5.6.7>"));
        config::display_creation(true);
        ref et1("abc@fc12", ids, 0, alloc);
        CHECK((eterm(et1).to_string()) == ("#Ref<abc@fc12.5.6.7>"));
        CHECK((et) != (et1));
        CHECK((et1) != (et2));
    }

    {
        uint32_t ids[] = {1,2,3};
        ref p1("abc@fc12", ids, 4, alloc);
        ref p2("abc@fc12", ids, 4);
        CHECK((p1) == (p2));
        ids[0] = 4;
        ref p3("abc@fc12", ids, 4);
        CHECK((p1) != (p3));
        ids[0] = 1;
        ids[1] = 4;
        ref p4("abc@fc12", ids, 4);
        CHECK((p1) != (p4));
        ids[1] = 2;
        ids[2] = 4;
        ref p5("abc@fc12", ids, 4);
        CHECK((p1) != (p5));
        ids[2] = 3;
        ref p6("abc@fc12", ids, 4);
        CHECK((p1) == (p6));
        ref p7("abc@fc12", ids, 5);
        CHECK((p1) != (p7));
    }
}

TEST_CASE("test_tuple")
{
    allocator_t alloc;
    {
        tuple et2(10, alloc);
        CHECK(!et2.initialized());
    }
    {
        eterm l[] = { 
            eterm(atom("abc")),
            eterm(atom("efg"))
        };
        eterm et = tuple(l);
        CHECK(et.initialized());
    }

    {
        tuple t{1, 2, 3, "abc", 2.0, atom("efg")};
        eterm et = t;
        CHECK(et.initialized());
    }

    eterm l[] = { 
        eterm(atom("abc")),
        eterm(atom("efg")),
        eterm(atom("eee")),
        eterm(atom("fff"))
    };

    tuple et(sizeof(l)/sizeof(eterm), alloc);

    for (size_t i=0; i < sizeof(l)/sizeof(eterm); i++)
        et.push_back(l[i]);

    // Note that now the tuple owns previously dangling eterm pointers
    // in the list[] array.
    CHECK(et.initialized());
    CHECK((4u) == (et.size()));
    CHECK((et[1].to_string()) == ("efg"));
}

TEST_CASE("test_tuple2")
{
    allocator_t alloc;
    for (int i=0; i < 3; i++) {
        eterm items[] = { eterm(atom("Abc")), eterm(atom("efg")) };
        tuple et(2, alloc);
        et.push_back(items[0]);
        et.push_back(items[1]);
        CHECK(et.initialized());
        CHECK((2u) == (et.size()));
        CHECK((et[1].to_string()) == ("efg"));
        eterm term(et);
        CHECK((term.to_string()) == ("{'Abc',efg}"));
    }
}

TEST_CASE("test_tuple3")
{
    allocator_t alloc;
    {
        tuple t = tuple::make(1, alloc);
        CHECK((1ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
    }
    {
        const tuple& t = tuple::make(1, 2, alloc);
        CHECK((2ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
        CHECK((2) == (t[1].to_long()));
    }
    {
        const tuple& t = tuple::make(1,2,3, alloc);
        CHECK((3ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
        CHECK((2) == (t[1].to_long()));
        CHECK((3) == (t[2].to_long()));
    }
    {
        const tuple& t = tuple::make(1,2,3,4, alloc);
        CHECK((4ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
        CHECK((2) == (t[1].to_long()));
        CHECK((3) == (t[2].to_long()));
        CHECK((4) == (t[3].to_long()));
    }
    {
        const tuple& t = tuple::make(1,2,3,4,5, alloc);
        CHECK((5ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
        CHECK((2) == (t[1].to_long()));
        CHECK((3) == (t[2].to_long()));
        CHECK((4) == (t[3].to_long()));
        CHECK((5) == (t[4].to_long()));
    }
    {
        const tuple& t = tuple::make(1,2,3,4,5,6, alloc);
        CHECK((6ul) == (t.size()));
        CHECK((1) == (t[0].to_long()));
        CHECK((2) == (t[1].to_long()));
        CHECK((3) == (t[2].to_long()));
        CHECK((4) == (t[3].to_long()));
        CHECK((5) == (t[4].to_long()));
        CHECK((6) == (t[5].to_long()));
    }
}

TEST_CASE("test_trace")
{
    allocator_t alloc;
    {
        trace tr1(1, 2, 3, epid("a@host",5,1,0,alloc), 4, alloc);
        eterm et1(tr1);
        trace tr2(1, 6, 3, epid("a@host",5,1,0,alloc), 4, alloc);
        eterm et2(tr2);
        trace tr3(1, 2, 6, epid("a@host",5,1,0,alloc), 4, alloc);
        eterm et3(tr3);
        trace tr4(1, 2, 3, epid("a@host",6,1,0,alloc), 4, alloc);
        eterm et4(tr4);
        trace tr5(1, 2, 3, epid("a@host",5,1,0,alloc), 6, alloc);
        eterm et5(tr5);
        CHECK(et1.initialized());
        CHECK((TRACE) == (et1.type()));
        CHECK(et1 == et1);
        CHECK(et1 != et2);
        CHECK(et1 != et3);
        CHECK(et1 != et4);
        CHECK(et1 != et5);
        CHECK((et1.to_string()) == ("{1,2,3,#Pid<a@host.5.1>,4}"));
    }
}

TEST_CASE("test_varbind")
{
    allocator_t alloc;

    varbind binding1;
    EIXX_DECL_ATOM(Name);
    binding1.bind(am_Name,       20.0);
    binding1.bind(atom("Long"),  123);
    varbind binding2;
    binding2.bind(am_Name,       atom("test"));
    binding2.bind(atom("Other"), "vasya");

    binding1.merge(binding2);

    CHECK((3ul) == (binding1.count()));
    CHECK(binding1[am_Name]);
    CHECK((eterm(20.0)) == (binding1.get(am_Name)));

#if __cplusplus >= 201103L
    EIXX_DECL_ATOM_VAR(am_a, "A");
    EIXX_DECL_ATOM_VAR(am_b, "B");
    EIXX_DECL_ATOM_VAR(am_c, "C");

    varbind binding3{ {am_a, 10}, {am_b, 200.0}, {"C", "abc"} };
    CHECK((3u) == (binding3.count()));

    CHECK((10) == (binding3[am_a]->to_long()));
    CHECK((200.0) == (binding3[am_b]->to_double()));
    CHECK((binding3[am_c]->to_str()) == ("abc"));

    eterm term = eterm::format("{ok, A::int(), B::float(), C::string()}");
    eterm got0 = eterm::format("{ok, 10, 200.0, \"abc\"}");
    eterm got1 = term.apply({{am_a, 10}, {am_b, 200.0}, {"C", "abc"}});
    eterm got2 = term.apply({{am_a, 10}, {am_b, 200.0}, {am_c, "abc"}});
    eterm got3 = term.apply(binding3);

    CHECK(got0 == got1);
    CHECK(got0 == got2);
    CHECK(got0 == got3);
#endif
}

eterm f() {
    eterm a("abcd");
    return a;
}

TEST_CASE("test_assign")
{
    {
        eterm a = f();
        CHECK((STRING) == (a.type()));
        CHECK((a.to_str()) == ("abcd"));
    }

    eterm a;
    {
        a.set( f() );
        CHECK((STRING) == (a.type()));
        CHECK((a.to_str()) == ("abcd"));
    }
    {
        a = f();
        CHECK((STRING) == (a.type()));
        CHECK((a.to_str()) == ("abcd"));
    }
    {
        eterm b("abcd");
        eterm c = b;
        CHECK((STRING) == (c.type()));
        CHECK((c.to_str()) == ("abcd"));
        c = "ddd";
        CHECK((STRING) == (c.type()));
        CHECK((c.to_str()) == ("ddd"));
        c.set( f() );
        CHECK((STRING) == (c.type()));
        CHECK((c.to_str()) == ("abcd"));
    }
}

TEST_CASE("test_cast")
{
    {
        allocator_t alloc;

        eterm items[] = { eterm(true) };

        {
            list l(items, alloc);
        }

        eterm ll[] = { 
            eterm(list(items)),
            eterm(tuple(items)),
            eterm(atom("test")),
            eterm(123),
            eterm(1.0),
            eterm(true),
            eterm("ABC")
        };

        const list&  l = ll[0].to_list();
        const tuple& t = ll[1].to_tuple();

        CHECK((true) == (t[0].to_bool()));
        CHECK((true) == (l.begin()->to_bool()));

        tuple et(ll, alloc);
        CHECK((sizeof(ll) / sizeof(eterm)) == (et.size()));

        CHECK((1u) == (ll[0].to_list().length()));
        CHECK((1u) == (ll[1].to_tuple().size()));
        CHECK((ll[2].to_atom()) == ("test"));
        CHECK((123) == (ll[3].to_long()));
        CHECK((1.0) == (ll[4].to_double()));
        CHECK((true) == (ll[5].to_bool()));
        CHECK((ll[6].to_str()) == ("ABC"));
    }
}

TEST_CASE("test_cast2")
{
    allocator_t alloc;
    { eterm t( eterm::cast(1)   ); CHECK((LONG) == (t.type())); }
    { eterm t( eterm::cast(1.0) ); CHECK((DOUBLE) == (t.type())); }
    { eterm t( eterm::cast(true)); CHECK((BOOL) == (t.type())); }
    { eterm t( eterm::cast("ab")); CHECK((STRING) == (t.type())); }
}


