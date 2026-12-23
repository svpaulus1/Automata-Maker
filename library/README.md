# AT_project: an automata library in C++

CISS362 (Introduction to Automata Theory, Languages, and Computation), Project 2.

A header-only C++17 library of class templates for

| Header | Contents |
|---|---|
| `include/STL_util.h` | recursive `std::to_string`, `std::hash`, `operator<<` for STL containers; set operations (`\|`, `&`, `-`, `^`, `crossprod`, `powset`, `is_member`, `is_subset`) |
| `include/DFA.h` | `DFA<S, Q>`: acceptance, IDs, complement, intersection, union, difference, Hopcroft minimization, equivalence |
| `include/NFA.h` | `NFA<S, Q>` with ε-moves: acceptance, union, concatenation, star, subset construction, NFA → regex |
| `include/Regex.h` | `Regex<S>`: parser/printer, acceptance by Brzozowski derivatives, Thompson's construction |
| `include/CFG.h` | `CFG<T>`: CYK recognizer **and parser** for arbitrary grammars (parse trees), CYK table, CFG → PDA |
| `include/PDA.h` | `PDA<S, Q, G>`: exact acceptance by final state / empty stack (post* saturation), accepting computations |
| `include/SLR.h` | `SLRParser<T>`: SLR(1) shift-reduce parser (optional part) |
| `include/TM.h` | `TM<S, Q>`: Turing machines (optional part) |
| `include/automata.h` | everything |

Symbols and states are template parameters: strings, chars, ints, pairs,
sets, any mixture of STL containers, or your own classes.

The manual (how to use the library + the algorithms) is
[`doc/manual.pdf`](doc/manual.pdf), built from [`doc/manual.tex`](doc/manual.tex).

## Build

```bash
make test
```

```bash
make demo
```

```bash
make doc
```

Or just add `include/` to your include path: `g++ -std=c++17 -Iinclude main.cpp`.

## Example

```cpp
#include "automata.h"

int main()
{
    typedef std::string S_t;
    typedef std::string Q_t;
    DFA< S_t, Q_t >::Delta_type delta;
    delta[{"q0", "a"}] = "q0";  delta[{"q0", "b"}] = "q1";
    delta[{"q1", "a"}] = "q1";  delta[{"q1", "b"}] = "q2";
    delta[{"q2", "a"}] = "q0";  delta[{"q2", "b"}] = "q2";
    DFA< S_t, Q_t > M({"a", "b"}, {"q0", "q1", "q2"}, "q0", {"q2"}, delta);

    std::vector< S_t > w {"a", "b", "a", "a"};
    std::cout << M(w) << '\n';                        // 0
    for (auto & id : M.IDs(w)) std::cout << id << '\n';
    std::cout << M.minimize();

    auto r = Regex< char >::parse("(a|b)*abb");
    std::cout << r(std::string("aabb")) << '\n';      // 1
    std::cout << r.to_NFA().to_DFA().minimize().renumber();

    auto G = CFG< std::string >::from_string("S -> a S b | ε");
    std::cout << *G.parse_tree(std::vector< S_t >{"a", "a", "b", "b"}) << '\n';
    // (S a (S a (S ε) b) b)
}
```

## Tests

`make test` runs seven test programs (about 540,000 checks). Most of them
compare two independent algorithms on random inputs (for example Hopcroft vs.
Moore minimization, regex derivatives vs. `std::regex` vs. Thompson NFA, CYK
vs. a bounded enumeration of the language, SLR(1) vs. CYK parse trees, PDA
post* vs. CYK). They pass with GCC and Clang, with `-Wall -Wextra -pedantic`
and with `-fsanitize=address,undefined`.
