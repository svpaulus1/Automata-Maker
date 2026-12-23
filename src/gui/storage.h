//=============================================================================
// storage.h -- machines as JSON
//=============================================================================
#ifndef GUI_STORAGE_H
#define GUI_STORAGE_H

#include "model.h"

#include <QJsonObject>

namespace storage
{
    QJsonObject to_json(const core::Machine & m);
    // Throws std::runtime_error if o does not describe a machine of this kind.
    core::Machine from_json(core::Kind kind, const QJsonObject & o);
}

#endif
