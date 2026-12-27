//=============================================================================
// examples.h -- the machines, grammars and expressions in the Examples menu
//=============================================================================
#ifndef CORE_EXAMPLES_H
#define CORE_EXAMPLES_H

#include "model.h"

namespace core
{
    struct MachineExample
    {
        std::string title;
        Machine machine;
        std::string input;
    };

    struct TextExample
    {
        std::string title;
        std::string text;
        std::string input;
        bool spaced = false;                    // grammars only
        std::string description;
        bool shorthand = false;                 // regexes only, see grammar.h
    };

    // The first example of every list is what a new window starts with.
    std::vector< MachineExample > machine_examples(Kind kind);
    std::vector< TextExample > grammar_examples();
    std::vector< TextExample > regex_examples();
}

#endif
