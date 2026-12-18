/*
** NYANIKO PROJECT, 2026
** AvatarConfig.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <QList>
#include <QString>

#include <optional>

struct AvatarParameter
{
    QString name;
    QString type; // Bool, Int or Float
    bool readable = false; // VRChat sends its value
    bool writable = false; // VRChat accepts new values
};

struct AvatarConfig
{
    QString name;
    QList<AvatarParameter> parameters;
};

// Reads the list of parameters that VRChat writes to disk for each avatar used
// with OSC enabled. Returns nothing if there is none (yet) for this avatar.
std::optional<AvatarConfig> loadAvatarConfig(const QString &avatarId);
