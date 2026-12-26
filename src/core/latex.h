//=============================================================================
// latex.h
//
// A drawing as LaTeX code: TikZ with its "automata" library, written the way
// one would by hand (states, then one \path with all arrows), so that it can
// be pasted into a document and changed there.
//=============================================================================
#ifndef CORE_LATEX_H
#define CORE_LATEX_H

#include "model.h"

#include <map>
#include <string>
#include <utility>

namespace core
{
    // How the canvas draws an arrow, for a picture that looks the same.
    struct ArrowShape
    {
        double bend = 0;        // degrees between it and a straight line, positive: to the left
        int loop = 90;          // the direction of a loop in degrees, 90 is up
        double label = 0.5;     // where the label is, from 0 (tail) to 1 (head),
        bool right = false;     // and whether it is on the right
    };
    typedef std::map< std::pair< int, int >, ArrowShape > ArrowShapes;      // (from, to)

    std::string latex_picture(const Machine & m, const ArrowShapes & shapes);
    // The picture in a document of its own.
    std::string latex_document(const Machine & m, const ArrowShapes & shapes);

    // A state name or symbol for math mode: "q10" is q_{10}, "{q0, q1}" a set.
    std::string latex_math(const std::string & text);
}

#endif
