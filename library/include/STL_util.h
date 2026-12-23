//=============================================================================
// STL_util.h
//
// Utilities that the automata library is built on:
//
//   * std::to_string extended (recursively) to char, bool, const char *,
//     std::string, std::pair, std::tuple, std::vector, std::list, std::deque,
//     std::set, std::unordered_set, std::map, std::unordered_map, and any
//     mixture of these.  Unordered containers are printed in a canonical
//     (sorted) order so that two equal sets always print the same way.
//     Ordered printing with a user supplied "less" is also available:
//         std::to_string(X, less)
//
//   * std::hash extended to std::pair, std::tuple, std::vector, std::list,
//     std::deque, std::set, std::unordered_set, std::map, std::unordered_map
//     (recursively).  The hash of an unordered container does not depend on
//     the iteration order, so it is consistent with operator==.
//
//   * operator<< for all of the above (implemented with std::to_string).
//
//   * Set operations on std::set and std::unordered_set:
//         is_member(e, X), has(X, e), is_subset(X, Y)
//         X | Y, X |= Y        union
//         X & Y, X &= Y        intersection
//         X - Y, X -= Y        difference
//         X ^ Y, X ^= Y        symmetric difference
//         crossprod(X, Y), X * Y   cross product (set of std::pair)
//         powset(X)            powerset
//
// Everything is header-only.
//=============================================================================
#ifndef STL_UTIL_H
#define STL_UTIL_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

//=============================================================================
// Prototypes of std::to_string extensions
//
// All prototypes are declared before any definition so that the recursive
// calls inside the templates find every overload.
//=============================================================================
namespace std
{
    inline std::string to_string(char c);
    inline std::string to_string(bool b);
    inline std::string to_string(const char * s);
    inline std::string to_string(const std::string & x);

    template < typename S, typename T >
    std::string to_string(const std::pair< S, T > & x);

    template < typename... Ts >
    std::string to_string(const std::tuple< Ts... > & x);

    template < typename T, typename A >
    std::string to_string(const std::vector< T, A > & x);

    template < typename T, typename A >
    std::string to_string(const std::list< T, A > & x);

    template < typename T, typename A >
    std::string to_string(const std::deque< T, A > & x);

    template < typename T, typename C, typename A >
    std::string to_string(const std::set< T, C, A > & x);

    template < typename T, typename H, typename E, typename A >
    std::string to_string(const std::unordered_set< T, H, E, A > & x);

    template < typename K, typename V, typename C, typename A >
    std::string to_string(const std::map< K, V, C, A > & x);

    template < typename K, typename V, typename H, typename E, typename A >
    std::string to_string(const std::unordered_map< K, V, H, E, A > & x);

    // Ordered printing: the elements (keys for maps) are sorted with less.
    template < typename T, typename C, typename A, typename LESS >
    std::string to_string(const std::set< T, C, A > & x, LESS less);

    template < typename T, typename H, typename E, typename A, typename LESS >
    std::string to_string(const std::unordered_set< T, H, E, A > & x,
                          LESS less);

    template < typename K, typename V, typename H, typename E, typename A,
               typename LESS >
    std::string to_string(const std::unordered_map< K, V, H, E, A > & x,
                          LESS less);
}

//=============================================================================
// Prototypes of std::hash extensions
//=============================================================================
namespace std
{
    template < typename S, typename T >
    struct hash< std::pair< S, T > >;

    template < typename... Ts >
    struct hash< std::tuple< Ts... > >;

    template < typename T, typename A >
    struct hash< std::vector< T, A > >;

    template < typename T, typename A >
    struct hash< std::list< T, A > >;

    template < typename T, typename A >
    struct hash< std::deque< T, A > >;

    template < typename T, typename C, typename A >
    struct hash< std::set< T, C, A > >;

    template < typename T, typename H, typename E, typename A >
    struct hash< std::unordered_set< T, H, E, A > >;

    template < typename K, typename V, typename C, typename A >
    struct hash< std::map< K, V, C, A > >;

    template < typename K, typename V, typename H, typename E, typename A >
    struct hash< std::unordered_map< K, V, H, E, A > >;
}

//=============================================================================
// Implementation details (not part of the public interface)
//=============================================================================
namespace stl_util_detail
{
    //-------------------------------------------------------------------------
    // orderable<T>::value is true if values of type T can be compared with <.
    // std containers declare operator< for every element type, so they are
    // handled recursively; unordered containers are never orderable.
    //-------------------------------------------------------------------------
    template < typename T, typename = void >
    struct has_less : std::false_type {};

    template < typename T >
    struct has_less< T, std::void_t< decltype(std::declval< const T & >()
                                              < std::declval< const T & >()) > >
        : std::true_type {};

    template < typename T >
    struct orderable : has_less< T > {};

    template < typename S, typename T >
    struct orderable< std::pair< S, T > >
        : std::bool_constant< orderable< S >::value && orderable< T >::value > {};

    template < typename... Ts >
    struct orderable< std::tuple< Ts... > >
        : std::bool_constant< (orderable< Ts >::value && ...) > {};

    template < typename T, typename A >
    struct orderable< std::vector< T, A > > : orderable< T > {};

    template < typename T, typename A >
    struct orderable< std::list< T, A > > : orderable< T > {};

    template < typename T, typename A >
    struct orderable< std::deque< T, A > > : orderable< T > {};

    template < typename T, typename C, typename A >
    struct orderable< std::set< T, C, A > > : orderable< T > {};

    template < typename K, typename V, typename C, typename A >
    struct orderable< std::map< K, V, C, A > >
        : std::bool_constant< orderable< K >::value && orderable< V >::value > {};

    template < typename T, typename H, typename E, typename A >
    struct orderable< std::unordered_set< T, H, E, A > > : std::false_type {};

    template < typename K, typename V, typename H, typename E, typename A >
    struct orderable< std::unordered_map< K, V, H, E, A > > : std::false_type {};

    //-------------------------------------------------------------------------
    // Join strings with ", " and surround with begin/end.
    //-------------------------------------------------------------------------
    inline std::string join(const std::vector< std::string > & parts,
                            const std::string & begin,
                            const std::string & end,
                            const std::string & sep = ", ")
    {
        std::string ret = begin;
        for (std::size_t i = 0; i < parts.size(); ++i)
        {
            if (i > 0) ret += sep;
            ret += parts[i];
        }
        ret += end;
        return ret;
    }

    //-------------------------------------------------------------------------
    // Convert the elements of a sequence container to strings, in order.
    //-------------------------------------------------------------------------
    template < typename C >
    std::string sequence_to_string(const C & x,
                                   const std::string & begin,
                                   const std::string & end)
    {
        using std::to_string;
        std::vector< std::string > parts;
        for (const auto & e : x) parts.push_back(to_string(e));
        return join(parts, begin, end);
    }

    //-------------------------------------------------------------------------
    // Shortlex order on strings: shorter strings first, then lexicographic.
    //-------------------------------------------------------------------------
    inline bool shortlex_less(const std::string & a, const std::string & b)
    {
        if (a.size() != b.size()) return a.size() < b.size();
        return a < b;
    }

    //-------------------------------------------------------------------------
    // Canonical order for elements of an unordered container: by value if
    // the type supports <, otherwise by the string representation in shortlex
    // order (the string representation is itself canonical, so equal values
    // always have equal strings).
    //-------------------------------------------------------------------------
    template < typename T, typename Key, typename ToString >
    std::vector< std::string >
    canonical_strings(const std::vector< const T * > & elems,
                      Key key, ToString tostr)
    {
        using K = std::decay_t< decltype(key(*elems[0])) >;
        std::vector< std::pair< const T *, std::string > > v;
        v.reserve(elems.size());
        for (const T * p : elems) v.emplace_back(p, tostr(*p));
        if constexpr (orderable< K >::value)
        {
            std::sort(v.begin(), v.end(),
                      [&](const auto & a, const auto & b)
                      { return key(*a.first) < key(*b.first); });
        }
        else
        {
            std::sort(v.begin(), v.end(),
                      [](const auto & a, const auto & b)
                      { return shortlex_less(a.second, b.second); });
        }
        std::vector< std::string > ret;
        ret.reserve(v.size());
        for (auto & e : v) ret.push_back(std::move(e.second));
        return ret;
    }

    //-------------------------------------------------------------------------
    // Hash mixing.  mix() is the splitmix64 finalizer.
    //-------------------------------------------------------------------------
    inline std::size_t mix(std::size_t h)
    {
        std::uint64_t z = static_cast< std::uint64_t >(h)
                          + 0x9e3779b97f4a7c15ULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return static_cast< std::size_t >(z ^ (z >> 31));
    }

    inline void hash_combine(std::size_t & seed, std::size_t h)
    {
        seed ^= mix(h) + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
    }

    template < typename T >
    std::size_t hash_value(const T & x)
    {
        return std::hash< T >{}(x);
    }

    // Order dependent hash (sequences, std::set, std::map).
    template < typename C >
    std::size_t hash_ordered(const C & x, std::size_t seed)
    {
        for (const auto & e : x)
            hash_combine(seed, hash_value< std::decay_t< decltype(e) > >(e));
        hash_combine(seed, x.size());
        return seed;
    }

    // Order independent hash (unordered containers): a sum of mixed hashes.
    // Two unordered_sets that are == always have the same hash, no matter
    // how their buckets are laid out.
    template < typename C >
    std::size_t hash_unordered(const C & x, std::size_t seed)
    {
        std::size_t sum = 0;
        for (const auto & e : x)
            sum += mix(hash_value< std::decay_t< decltype(e) > >(e));
        hash_combine(seed, sum);
        hash_combine(seed, x.size());
        return seed;
    }

    //-------------------------------------------------------------------------
    // has_find< T, E >: does T have a member function find(const E &)?
    //-------------------------------------------------------------------------
    template < typename T, typename E, typename = void >
    struct has_find : std::false_type {};

    template < typename T, typename E >
    struct has_find< T, E, std::void_t< decltype(std::declval< const T & >()
                                                 .find(std::declval< const E & >())) > >
        : std::true_type {};
}

//=============================================================================
// Implementation of std::to_string extensions
//=============================================================================
namespace std
{
    inline std::string to_string(char c)
    {
        return std::string(1, c);
    }

    inline std::string to_string(bool b)
    {
        return b ? "true" : "false";
    }

    inline std::string to_string(const char * s)
    {
        return std::string(s);
    }

    inline std::string to_string(const std::string & x)
    {
        return x;
    }

    template < typename S, typename T >
    std::string to_string(const std::pair< S, T > & x)
    {
        return std::string("(") + to_string(x.first) + ", "
               + to_string(x.second) + ")";
    }

    template < typename... Ts >
    std::string to_string(const std::tuple< Ts... > & x)
    {
        std::vector< std::string > parts;
        std::apply([&](const auto &... e)
                   { (parts.push_back(to_string(e)), ...); }, x);
        return stl_util_detail::join(parts, "(", ")");
    }

    template < typename T, typename A >
    std::string to_string(const std::vector< T, A > & x)
    {
        return stl_util_detail::sequence_to_string(x, "[", "]");
    }

    template < typename T, typename A >
    std::string to_string(const std::list< T, A > & x)
    {
        return stl_util_detail::sequence_to_string(x, "[", "]");
    }

    template < typename T, typename A >
    std::string to_string(const std::deque< T, A > & x)
    {
        return stl_util_detail::sequence_to_string(x, "[", "]");
    }

    template < typename T, typename C, typename A >
    std::string to_string(const std::set< T, C, A > & x)
    {
        return stl_util_detail::sequence_to_string(x, "{", "}");
    }

    template < typename T, typename H, typename E, typename A >
    std::string to_string(const std::unordered_set< T, H, E, A > & x)
    {
        if (x.empty()) return "{}";
        std::vector< const T * > elems;
        elems.reserve(x.size());
        for (const T & e : x) elems.push_back(&e);
        auto parts = stl_util_detail::canonical_strings(
            elems,
            [](const T & e) -> const T & { return e; },
            [](const T & e) { return to_string(e); });
        return stl_util_detail::join(parts, "{", "}");
    }

    template < typename K, typename V, typename C, typename A >
    std::string to_string(const std::map< K, V, C, A > & x)
    {
        std::vector< std::string > parts;
        for (const auto & kv : x)
            parts.push_back(to_string(kv.first) + ":" + to_string(kv.second));
        return stl_util_detail::join(parts, "{", "}");
    }

    template < typename K, typename V, typename H, typename E, typename A >
    std::string to_string(const std::unordered_map< K, V, H, E, A > & x)
    {
        if (x.empty()) return "{}";
        using P = typename std::unordered_map< K, V, H, E, A >::value_type;
        std::vector< const P * > elems;
        elems.reserve(x.size());
        for (const P & e : x) elems.push_back(&e);
        auto parts = stl_util_detail::canonical_strings(
            elems,
            [](const P & e) -> const K & { return e.first; },
            [](const P & e)
            { return to_string(e.first) + ":" + to_string(e.second); });
        return stl_util_detail::join(parts, "{", "}");
    }

    template < typename T, typename C, typename A, typename LESS >
    std::string to_string(const std::set< T, C, A > & x, LESS less)
    {
        std::vector< const T * > v;
        for (const T & e : x) v.push_back(&e);
        std::sort(v.begin(), v.end(),
                  [&](const T * a, const T * b) { return less(*a, *b); });
        std::vector< std::string > parts;
        for (const T * p : v) parts.push_back(to_string(*p));
        return stl_util_detail::join(parts, "{", "}");
    }

    template < typename T, typename H, typename E, typename A, typename LESS >
    std::string to_string(const std::unordered_set< T, H, E, A > & x,
                          LESS less)
    {
        std::vector< const T * > v;
        for (const T & e : x) v.push_back(&e);
        std::sort(v.begin(), v.end(),
                  [&](const T * a, const T * b) { return less(*a, *b); });
        std::vector< std::string > parts;
        for (const T * p : v) parts.push_back(to_string(*p));
        return stl_util_detail::join(parts, "{", "}");
    }

    template < typename K, typename V, typename H, typename E, typename A,
               typename LESS >
    std::string to_string(const std::unordered_map< K, V, H, E, A > & x,
                          LESS less)
    {
        using P = typename std::unordered_map< K, V, H, E, A >::value_type;
        std::vector< const P * > v;
        for (const P & e : x) v.push_back(&e);
        std::sort(v.begin(), v.end(),
                  [&](const P * a, const P * b)
                  { return less(a->first, b->first); });
        std::vector< std::string > parts;
        for (const P * p : v)
            parts.push_back(to_string(p->first) + ":" + to_string(p->second));
        return stl_util_detail::join(parts, "{", "}");
    }
}

//=============================================================================
// Implementation of std::hash extensions
//=============================================================================
namespace std
{
    template < typename S, typename T >
    struct hash< std::pair< S, T > >
    {
        std::size_t operator()(const std::pair< S, T > & x) const
        {
            std::size_t seed = 0x2545f4914f6cdd1dULL;
            stl_util_detail::hash_combine(seed, std::hash< S >{}(x.first));
            stl_util_detail::hash_combine(seed, std::hash< T >{}(x.second));
            return seed;
        }
    };

    template < typename... Ts >
    struct hash< std::tuple< Ts... > >
    {
        std::size_t operator()(const std::tuple< Ts... > & x) const
        {
            std::size_t seed = 0x6a09e667f3bcc909ULL;
            std::apply([&](const auto &... e)
                       {
                           (stl_util_detail::hash_combine(
                                seed,
                                std::hash< std::decay_t< decltype(e) > >{}(e)),
                            ...);
                       }, x);
            return seed;
        }
    };

    template < typename T, typename A >
    struct hash< std::vector< T, A > >
    {
        std::size_t operator()(const std::vector< T, A > & x) const
        {
            return stl_util_detail::hash_ordered(x, 0x510e527fade682d1ULL);
        }
    };

    template < typename T, typename A >
    struct hash< std::list< T, A > >
    {
        std::size_t operator()(const std::list< T, A > & x) const
        {
            return stl_util_detail::hash_ordered(x, 0x9b05688c2b3e6c1fULL);
        }
    };

    template < typename T, typename A >
    struct hash< std::deque< T, A > >
    {
        std::size_t operator()(const std::deque< T, A > & x) const
        {
            return stl_util_detail::hash_ordered(x, 0x1f83d9abfb41bd6bULL);
        }
    };

    template < typename T, typename C, typename A >
    struct hash< std::set< T, C, A > >
    {
        std::size_t operator()(const std::set< T, C, A > & x) const
        {
            return stl_util_detail::hash_ordered(x, 0x5be0cd19137e2179ULL);
        }
    };

    template < typename T, typename H, typename E, typename A >
    struct hash< std::unordered_set< T, H, E, A > >
    {
        std::size_t operator()(const std::unordered_set< T, H, E, A > & x) const
        {
            return stl_util_detail::hash_unordered(x, 0xcbbb9d5dc1059ed8ULL);
        }
    };

    template < typename K, typename V, typename C, typename A >
    struct hash< std::map< K, V, C, A > >
    {
        std::size_t operator()(const std::map< K, V, C, A > & x) const
        {
            std::size_t seed = 0x629a292a367cd507ULL;
            for (const auto & kv : x)
            {
                stl_util_detail::hash_combine(seed, std::hash< K >{}(kv.first));
                stl_util_detail::hash_combine(seed, std::hash< V >{}(kv.second));
            }
            return seed;
        }
    };

    template < typename K, typename V, typename H, typename E, typename A >
    struct hash< std::unordered_map< K, V, H, E, A > >
    {
        std::size_t operator()(const std::unordered_map< K, V, H, E, A > & x) const
        {
            std::size_t sum = 0;
            for (const auto & kv : x)
            {
                std::size_t h = 0x9159015a3070dd17ULL;
                stl_util_detail::hash_combine(h, std::hash< K >{}(kv.first));
                stl_util_detail::hash_combine(h, std::hash< V >{}(kv.second));
                sum += stl_util_detail::mix(h);
            }
            std::size_t seed = 0x152fecd8f70e5939ULL;
            stl_util_detail::hash_combine(seed, sum);
            stl_util_detail::hash_combine(seed, x.size());
            return seed;
        }
    };
}

//=============================================================================
// operator<< (implemented with std::to_string)
//=============================================================================
template < typename T0, typename T1 >
std::ostream & operator<<(std::ostream & out, const std::pair< T0, T1 > & x)
{
    return out << std::to_string(x);
}

template < typename... Ts >
std::ostream & operator<<(std::ostream & out, const std::tuple< Ts... > & x)
{
    return out << std::to_string(x);
}

template < typename T, typename A >
std::ostream & operator<<(std::ostream & out, const std::vector< T, A > & x)
{
    return out << std::to_string(x);
}

template < typename T, typename A >
std::ostream & operator<<(std::ostream & out, const std::list< T, A > & x)
{
    return out << std::to_string(x);
}

template < typename T, typename A >
std::ostream & operator<<(std::ostream & out, const std::deque< T, A > & x)
{
    return out << std::to_string(x);
}

template < typename T, typename C, typename A >
std::ostream & operator<<(std::ostream & out, const std::set< T, C, A > & x)
{
    return out << std::to_string(x);
}

template < typename T, typename H, typename E, typename A >
std::ostream & operator<<(std::ostream & out,
                          const std::unordered_set< T, H, E, A > & x)
{
    return out << std::to_string(x);
}

template < typename K, typename V, typename C, typename A >
std::ostream & operator<<(std::ostream & out, const std::map< K, V, C, A > & x)
{
    return out << std::to_string(x);
}

template < typename K, typename V, typename H, typename E, typename A >
std::ostream & operator<<(std::ostream & out,
                          const std::unordered_map< K, V, H, E, A > & x)
{
    return out << std::to_string(x);
}

//=============================================================================
// Membership
//=============================================================================

// is_member(e, X): e is in X.  Uses X.find(e) when X has it (sets, maps),
// otherwise a linear search (vectors, lists, ...).
template < typename S, typename T >
bool is_member(const S & e, const T & X)
{
    if constexpr (stl_util_detail::has_find< T, S >::value)
    {
        return X.find(e) != X.end();
    }
    else
    {
        return std::find(std::begin(X), std::end(X), e) != std::end(X);
    }
}

// has(X, e): same as is_member(e, X).
template < typename T, typename S >
bool has(const T & X, const S & e)
{
    return is_member(e, X);
}

// is_subset(X, Y): every element of X is in Y.
template < typename T0, typename T1 >
bool is_subset(const T0 & X, const T1 & Y)
{
    for (const auto & x : X)
        if (!is_member(x, Y)) return false;
    return true;
}

//=============================================================================
// Union
//=============================================================================
template < typename T, typename C, typename A >
std::set< T, C, A > & operator|=(std::set< T, C, A > & X,
                                 const std::set< T, C, A > & Y)
{
    X.insert(Y.begin(), Y.end());
    return X;
}

template < typename T, typename C, typename A >
std::set< T, C, A > operator|(std::set< T, C, A > X,
                              const std::set< T, C, A > & Y)
{
    X |= Y;
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A > &
operator|=(std::unordered_set< T, H, E, A > & X,
           const std::unordered_set< T, H, E, A > & Y)
{
    X.insert(Y.begin(), Y.end());
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A >
operator|(std::unordered_set< T, H, E, A > X,
          const std::unordered_set< T, H, E, A > & Y)
{
    X |= Y;
    return X;
}

//=============================================================================
// Intersection
//=============================================================================
template < typename T, typename C, typename A >
std::set< T, C, A > & operator&=(std::set< T, C, A > & X,
                                 const std::set< T, C, A > & Y)
{
    for (auto it = X.begin(); it != X.end();)
    {
        if (Y.find(*it) == Y.end()) it = X.erase(it);
        else ++it;
    }
    return X;
}

template < typename T, typename C, typename A >
std::set< T, C, A > operator&(std::set< T, C, A > X,
                              const std::set< T, C, A > & Y)
{
    X &= Y;
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A > &
operator&=(std::unordered_set< T, H, E, A > & X,
           const std::unordered_set< T, H, E, A > & Y)
{
    for (auto it = X.begin(); it != X.end();)
    {
        if (Y.find(*it) == Y.end()) it = X.erase(it);
        else ++it;
    }
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A >
operator&(const std::unordered_set< T, H, E, A > & X,
          const std::unordered_set< T, H, E, A > & Y)
{
    // iterate over the smaller set
    const auto & small = (X.size() <= Y.size() ? X : Y);
    const auto & large = (X.size() <= Y.size() ? Y : X);
    std::unordered_set< T, H, E, A > Z;
    for (const auto & e : small)
        if (large.find(e) != large.end()) Z.insert(e);
    return Z;
}

//=============================================================================
// Difference
//=============================================================================
template < typename T, typename C, typename A >
std::set< T, C, A > & operator-=(std::set< T, C, A > & X,
                                 const std::set< T, C, A > & Y)
{
    for (const auto & e : Y) X.erase(e);
    return X;
}

template < typename T, typename C, typename A >
std::set< T, C, A > operator-(std::set< T, C, A > X,
                              const std::set< T, C, A > & Y)
{
    X -= Y;
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A > &
operator-=(std::unordered_set< T, H, E, A > & X,
           const std::unordered_set< T, H, E, A > & Y)
{
    if (Y.size() < X.size())
    {
        for (const auto & e : Y) X.erase(e);
    }
    else
    {
        for (auto it = X.begin(); it != X.end();)
        {
            if (Y.find(*it) != Y.end()) it = X.erase(it);
            else ++it;
        }
    }
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A >
operator-(std::unordered_set< T, H, E, A > X,
          const std::unordered_set< T, H, E, A > & Y)
{
    X -= Y;
    return X;
}

//=============================================================================
// Symmetric difference
//=============================================================================
template < typename T, typename C, typename A >
std::set< T, C, A > operator^(const std::set< T, C, A > & X,
                              const std::set< T, C, A > & Y)
{
    return (X - Y) | (Y - X);
}

template < typename T, typename C, typename A >
std::set< T, C, A > & operator^=(std::set< T, C, A > & X,
                                 const std::set< T, C, A > & Y)
{
    X = X ^ Y;
    return X;
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A >
operator^(const std::unordered_set< T, H, E, A > & X,
          const std::unordered_set< T, H, E, A > & Y)
{
    return (X - Y) | (Y - X);
}

template < typename T, typename H, typename E, typename A >
std::unordered_set< T, H, E, A > &
operator^=(std::unordered_set< T, H, E, A > & X,
           const std::unordered_set< T, H, E, A > & Y)
{
    X = X ^ Y;
    return X;
}

//=============================================================================
// Cross product
//=============================================================================
template < typename T0, typename T1 >
std::set< std::pair< T0, T1 > > crossprod(const std::set< T0 > & X,
                                          const std::set< T1 > & Y)
{
    std::set< std::pair< T0, T1 > > Z;
    for (const auto & x : X)
        for (const auto & y : Y)
            Z.insert({x, y});
    return Z;
}

template < typename T0, typename T1 >
std::unordered_set< std::pair< T0, T1 > >
crossprod(const std::unordered_set< T0 > & X,
          const std::unordered_set< T1 > & Y)
{
    std::unordered_set< std::pair< T0, T1 > > Z;
    Z.reserve(X.size() * Y.size());
    for (const auto & x : X)
        for (const auto & y : Y)
            Z.insert({x, y});
    return Z;
}

template < typename T0, typename T1 >
std::set< std::pair< T0, T1 > > operator*(const std::set< T0 > & X,
                                          const std::set< T1 > & Y)
{
    return crossprod(X, Y);
}

template < typename T0, typename T1 >
std::unordered_set< std::pair< T0, T1 > >
operator*(const std::unordered_set< T0 > & X,
          const std::unordered_set< T1 > & Y)
{
    return crossprod(X, Y);
}

//=============================================================================
// Powerset
//=============================================================================
namespace stl_util_detail
{
    // Ret is the set-of-sets type, Elem the inner set type.
    template < typename Ret, typename Elem, typename T >
    Ret powset_(const T & X)
    {
        if (X.size() >= 63)
            throw std::length_error("powset: set is too large");
        std::vector< typename T::value_type > v(X.begin(), X.end());
        const std::uint64_t n = v.size();
        Ret Z;
        for (std::uint64_t mask = 0; mask < (std::uint64_t(1) << n); ++mask)
        {
            Elem s;
            for (std::uint64_t i = 0; i < n; ++i)
                if (mask & (std::uint64_t(1) << i)) s.insert(v[i]);
            Z.insert(std::move(s));
        }
        return Z;
    }
}

template < typename T >
std::set< std::set< T > > powset(const std::set< T > & X)
{
    return stl_util_detail::powset_< std::set< std::set< T > >,
                                     std::set< T > >(X);
}

template < typename T >
std::unordered_set< std::unordered_set< T > >
powset(const std::unordered_set< T > & X)
{
    return stl_util_detail::powset_< std::unordered_set< std::unordered_set< T > >,
                                     std::unordered_set< T > >(X);
}

//=============================================================================
// Helpers shared by the automata classes
//=============================================================================
namespace automata_detail
{
    // Unqualified to_string with std::to_string in scope, so that both the
    // std:: extensions above and user to_string overloads (found by ADL)
    // are considered.
    template < typename T >
    std::string str(const T & x)
    {
        using std::to_string;
        return to_string(x);
    }

    // Sort values canonically (by value if orderable, else by string).
    template < typename T, typename Container >
    std::vector< T > sorted(const Container & X)
    {
        std::vector< T > v(X.begin(), X.end());
        if constexpr (stl_util_detail::orderable< T >::value)
        {
            std::sort(v.begin(), v.end());
        }
        else
        {
            std::vector< std::pair< std::string, std::size_t > > keys;
            for (std::size_t i = 0; i < v.size(); ++i)
                keys.emplace_back(str(v[i]), i);
            std::sort(keys.begin(), keys.end(),
                      [](const auto & a, const auto & b)
                      {
                          return stl_util_detail::shortlex_less(a.first, b.first);
                      });
            std::vector< T > w;
            w.reserve(v.size());
            for (auto & k : keys) w.push_back(v[k.second]);
            v.swap(w);
        }
        return v;
    }

    // Left-justify s in a field of width w.
    inline std::string pad(const std::string & s, std::size_t w)
    {
        return s.size() >= w ? s : s + std::string(w - s.size(), ' ');
    }

    // Remove trailing blanks.
    inline std::string rtrim(std::string s)
    {
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }

    // Convert any iterable of symbols into a std::vector.
    template < typename S, typename Word >
    std::vector< S > to_vector(const Word & w)
    {
        return std::vector< S >(std::begin(w), std::end(w));
    }
}

#endif
