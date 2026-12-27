//=============================================================================
// shorthand.h
//
// Regular expressions in the shorthand of most programming languages (\d,
// [a-z], {3}, ...), read by the Pattern class of the library.  Only used
// inside the core, because this header needs the library.
//
// A symbol is a printable ASCII character here; the space is called ␣, so
// that it can be seen and is not taken for a separator.
//=============================================================================
#ifndef CORE_SHORTHAND_H
#define CORE_SHORTHAND_H

#include "automata.h"

#include <optional>
#include <string>
#include <vector>

namespace core
{
    typedef ::Regex< std::string > Rx;

    // The expression without the shorthand: \d becomes 0|1|...|9 and x{2}
    // becomes xx.  Nothing if this is impossible because of a lookahead or
    // of an anchor in the middle; shorthand_nfa() can do these.  Throws
    // std::invalid_argument if the syntax is wrong or the language is not regular.
    std::optional< Rx > shorthand_regex(const std::string & text);
    ::NFA< std::string, int > shorthand_nfa(const std::string & text);

    // The other way round: \d for 0|1|...|9, x{3} for xxx and so on.
    std::string shorthand_text(const Rx & r);
    // One character of the set, for example \d or [a-z_].
    std::string class_text(const std::vector< std::string > & symbols);

    // Every character of the input is a symbol, also a space.
    std::vector< std::string > shorthand_word(const std::string & input);
}

#endif
