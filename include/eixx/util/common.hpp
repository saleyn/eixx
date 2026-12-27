//----------------------------------------------------------------------------
/// \file common.hpp
//----------------------------------------------------------------------------
/// \namespace eixx EI C++ Interface Library
///
/// This file contains a set of commonly used functions.
//----------------------------------------------------------------------------
// Copyright (c) 2010 Serge Aleynikov <saleyn@gmail.com>
// Created: 2010-09-20
//----------------------------------------------------------------------------

#ifndef _EIXX_COMMON_HPP_
#define _EIXX_COMMON_HPP_

#include <string>
#include <sstream>
#include <stdexcept>
#include <atomic>
#include <cassert>
#include <eixx/util/compiler_hints.hpp>
#include <cctype>

#ifdef HAVE_CONFIG_H
#include <eixx/config.h>
#endif

#define ERL_MONITOR_P      19
#define ERL_DEMONITOR_P    20
#define ERL_MONITOR_P_EXIT 21
#define ERL_UNLINK_ID      35
#define ERL_UNLINK_ID_ACK  36

namespace eixx {


/// \def THROW_RUNTIME_ERROR(S)
/// Throw an <tt>std::runtime_error</tt> by allowing to use a stream
/// operator to create \a S.
#ifndef THROW_RUNTIME_ERROR
#define THROW_RUNTIME_ERROR(S) \
    do { \
        std::stringstream _s; _s << S; throw std::runtime_error(_s.str().c_str()); \
    } while(0)
#endif

/// \def ON_ERROR_CALLBACK(Client, S)
/// Invokes an error callback from within perc_client's implementation.
///
/// @param Connection is of type 'eixx::connection'
/// @param S      is the stream of elements to include in the message.
///               The elements can be concatinated with left shift
///               notation.
#define ON_ERROR_CALLBACK(Connection, S) \
    do { \
        std::stringstream __s; __s << S; \
        (Connection)->on_error(__s.str()); \
    } while(0)

/// Calculate <tt>a</tt> raised to the power of <tt>b</tt>.
template <typename T>
T inline power(T a, size_t b) {
    if (a==0) return 0;
    if (b==0) return 1;
    if (b==1) return a;
    return (b & (b-1)) == 0 ? power(a*a, b >> 1) : a*power(a*a, b >> 1);
}

int __inline__ log2(unsigned long n, uint8_t base = 2) {
    assert(n > 0);
    return n == 1 ? 0 : 1+log2(n/base, base);
}

/// Note, that bit_scan_forward(0) leads to UB
static __inline__ int bit_scan_forward(unsigned long v)
{
    return __builtin_ctzl(v);
}

/// Case-insensitive ASCII comparison of two strings.
inline bool iequals_ascii(const std::string& a, const char* b)
{
    size_t n = std::char_traits<char>::length(b);
    if (a.size() != n)
        return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

/// Wrapper for basic atomic operations over an integer.
template <typename T>
struct atomic {
    atomic(T a = 0): m_value(a) {
        // For now we just support 32bit signed and unsigned ints
        static_assert(sizeof(T) == 4);
    }
    T operator++ ()                 { return ref().fetch_add(1) + 1; }
    T operator-- ()                 { return ref().fetch_sub(1) - 1; }
    T operator++ (int)              { return ref().fetch_add(1); }
    operator T () const             { return m_value; }
    void operator= (const T& rhs)   { xchg(rhs); }
    void operator+= (const T& a)    { ref().fetch_add(a); }

    void xchg(const T& a)           { ref().store(a); }

    /// Returns the value before the operation.
    T cas(const T& a_old, const T& a_new) {
        uint32_t l_expected = a_old;
        ref().compare_exchange_strong(l_expected, a_new);
        return l_expected;
    }
private:
    uint32_t m_value;

    std::atomic_ref<uint32_t> ref() { return std::atomic_ref<uint32_t>(m_value); }
};
/// Return the index of a_string in the a_list using a_default index if
/// a_string is not found in the list.
template <size_t N>
int find_index(const char* (&a_list)[N], const char* a_string, int a_default=-1) {
    for (int i=0; i < N; i++)
        if (strcmp(a_string, a_list[i]) == 0)
            return i;
    return a_default;
}

} // namespace eixx

#endif // _EIXX_COMMON_HPP_

