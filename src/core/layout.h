//=============================================================================
// layout.h -- automatic placement of states
//=============================================================================
#ifndef CORE_LAYOUT_H
#define CORE_LAYOUT_H

#include "model.h"

namespace core
{
    // States are drawn as circles of this radius, stretched sideways when the
    // name does not fit.
    const double STATE_RADIUS = 28;
    double state_width(const std::string & name);

    // Columns by distance from the start state, each column ordered to keep
    // edges short.
    void auto_layout(Machine & m);
}

#endif
