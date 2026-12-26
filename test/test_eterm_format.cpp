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
#include <eixx/marshal/eterm_format.hpp>

using namespace eixx;

TEST_CASE("test_eterm_format_string")
{
    allocator_t alloc;

    eterm et( eterm::format(alloc, "~s", "abc") );

    REQUIRE((STRING) == (et.type()));
    REQUIRE((et.to_str()) == ("abc"));
}

TEST_CASE("test_eterm_format_binary")
{
    allocator_t alloc;

    eterm et = eterm::format(alloc, "<<\"abc\">>");

    REQUIRE((BINARY) == (et.type()));
    REQUIRE((std::string(et.to_binary().data(), et.to_binary().size())) == ("abc"));

    et = eterm::format(alloc, "<<65,66, 67>>");
    REQUIRE((BINARY) == (et.type()));
    REQUIRE((std::string(et.to_binary().data(), et.to_binary().size())) == ("ABC"));

    et = eterm::format(alloc, "<<>>");
    REQUIRE((BINARY) == (et.type()));
    REQUIRE((std::string(et.to_binary().data(), et.to_binary().size())) == (""));

    et = eterm::format(alloc, "<<\"\">>");
    REQUIRE((BINARY) == (et.type()));
    REQUIRE((std::string(et.to_binary().data(), et.to_binary().size())) == (""));

    CHECK_THROWS_AS(eterm::format("<<-1>>"), err_format_exception);
    CHECK_THROWS_AS(eterm::format("<<1,2 3>>"), err_format_exception);
}

TEST_CASE("test_eterm_format_atom")
{
    allocator_t alloc;

    eterm et( eterm::format(alloc, "~a", "abc") );

    REQUIRE((ATOM) == (et.type()));
    REQUIRE((et.to_atom()) == ("abc"));
}

TEST_CASE("test_eterm_format_long")
{
    allocator_t alloc;

    eterm et( eterm::format(alloc, "~i", 10) );

    REQUIRE((LONG) == (et.type()));
    REQUIRE((10) == (et.to_long()));

    et.set( eterm::format(alloc, "~l", -100l) );

    REQUIRE((LONG) == (et.type()));
    REQUIRE((-100) == (et.to_long()));

    et.set( eterm::format(alloc, "~u", 1000ul) );

    REQUIRE((LONG) == (et.type()));
    REQUIRE((1000) == (et.to_long()));
}

TEST_CASE("test_eterm_format_double")
{
    allocator_t alloc;

    eterm et( eterm::format("~f", 2.0) );

    REQUIRE((DOUBLE) == (et.type()));
    REQUIRE((2.0) == (et.to_double()));
}

TEST_CASE("test_eterm_format_tuple")
{
    allocator_t alloc;

    eterm et( eterm::format("{~i, ~f, ~a}", 1, 2.1, "abc") );

    REQUIRE((TUPLE) == (et.type()));
    REQUIRE((et.to_string()) == ("{1,2.1,abc}"));
}

TEST_CASE("test_eterm_format_list")
{
    allocator_t alloc;

    eterm et( eterm::format("[~i, ~f, ~a]", 1, 2.1, "abc") );

    REQUIRE((LIST) == (et.type()));
    REQUIRE((et.to_string()) == ("[1,2.1,abc]"));
}

TEST_CASE("test_eterm_format_const")
{
    allocator_t alloc;

    eterm et = eterm::format(alloc,
        "[~i, 10, 2.5, abc, \"efg\", {~f, ~i}, ~a]",
          1,                         2.1, 10, "xx");

    REQUIRE((LIST) == (et.type()));
    REQUIRE(("[1,10,2.5,abc,\"efg\",{2.1,10},xx]") == (et.to_string()));
}

TEST_CASE("test_eterm_format_compound")
{
    allocator_t alloc;

    eterm a(atom("xyz"));

    eterm et = eterm::format(alloc, 
        "[~i, [{~s, ~i}, {~a, ~i}], {~f, ~i}, ~w, ~a]", 
          1,   "ab", 2,  "xx", 3,   2.1, 10, &a, "abc");

    REQUIRE((LIST) == (et.type()));
    REQUIRE(("[1,[{\"ab\",2},{xx,3}],{2.1,10},xyz,abc]") == (et.to_string()));
}

TEST_CASE("test_eterm_var_type")
{
    REQUIRE((UNDEFINED) == (eterm::format("B").to_var().type()));
    REQUIRE((LONG) == (eterm::format("B::int()").to_var().type()));
    REQUIRE((LONG) == (eterm::format("B::byte()").to_var().type()));
    REQUIRE((LONG) == (eterm::format("B::char()").to_var().type()));
    REQUIRE((LONG) == (eterm::format("B::integer()").to_var().type()));
    REQUIRE((STRING) == (eterm::format("B::string()").to_var().type()));
    REQUIRE((ATOM) == (eterm::format("B::atom()").to_var().type()));
    REQUIRE((DOUBLE) == (eterm::format("B::float()").to_var().type()));
    REQUIRE((DOUBLE) == (eterm::format("B::double()").to_var().type()));
    REQUIRE((BINARY) == (eterm::format("B::binary()").to_var().type()));
    REQUIRE((BOOL) == (eterm::format("B::bool()").to_var().type()));
    REQUIRE((BOOL) == (eterm::format("B::boolean()").to_var().type()));
    REQUIRE((LIST) == (eterm::format("B::list()").to_var().type()));
    REQUIRE((TUPLE) == (eterm::format("B::tuple()").to_var().type()));
    REQUIRE((PID) == (eterm::format("B::pid()").to_var().type()));
    REQUIRE((REF) == (eterm::format("B::ref()").to_var().type()));
    REQUIRE((REF) == (eterm::format("B::reference()").to_var().type()));
    REQUIRE((PORT) == (eterm::format("B::port()").to_var().type()));
}

TEST_CASE("test_eterm_mfa_format")
{
    atom m, f;
    eterm args;

    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b()"));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b()."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b()\t"));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b()\t ."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b() "));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b()\n."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b( %comment\n)."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b().%comment"));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b(10)"));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b(10)."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "aa:bb(10)"));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b(10,20)."));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b(~i).", 10));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b(~f,~i).", 20.0, 10));
    REQUIRE_NOTHROW(eterm::format(m, f, args, "a:b([~i,1], {ok,'a'}).", 10));
}

TEST_CASE("test_eterm_mfa_format_bad")
{
    atom m, f;
    eterm args;

    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(1, %comment\n"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(1, %comment 2)."), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "("), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, ")"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "."), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "aa"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a("), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b("), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a.b()"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(10 20)"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(10. 20)"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(10.(20)"), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b(~i,~i]", 10, 20), err_format_exception);
    REQUIRE_THROWS_AS(eterm::format(m, f, args, "a:b([[~i,20],]", 10), err_format_exception);
}
