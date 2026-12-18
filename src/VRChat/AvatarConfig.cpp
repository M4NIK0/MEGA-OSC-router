/*
** NYANIKO PROJECT, 2026
** AvatarConfig.cpp
** File description:
** MEGA-OSC-router
*/

#include "AvatarConfig.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace
{
    // Directories in which VRChat may have created its "OSC" directory.
    QStringList vrchatDataDirectories()
    {
        const QString relativePath = "AppData/LocalLow/VRChat/VRChat";
#ifdef _WIN32
        return {QDir::home().filePath(relativePath)};
#else
        // Under Proton, it is in the prefix of the game (Steam app 438100),
        // in whichever Steam library the game is installed.
        QStringList libraries;
        for (const char *steam :
             {".local/share/Steam", ".steam/steam",
              ".var/app/com.valvesoftware.Steam/data/Steam"}) {
            const QString root = QDir::home().filePath(steam);
            libraries << root;

            QFile file(root + "/steamapps/libraryfolders.vdf");
            if (!file.open(QIODevice::ReadOnly))
                continue;
            static const QRegularExpression pathEntry(
                "\"path\"\\s+\"([^\"]+)\"");
            auto matches =
                pathEntry.globalMatch(QString::fromUtf8(file.readAll()));
            while (matches.hasNext())
                libraries << matches.next().captured(1);
        }

        QStringList directories;
        for (const QString &library : libraries)
            directories << library +
                               "/steamapps/compatdata/438100/pfx/drive_c/"
                               "users/steamuser/" +
                               relativePath;
        return directories;
#endif
    }
}

std::optional<AvatarConfig> loadAvatarConfig(const QString &avatarId)
{
    // The id comes from the network: never let it point to another directory.
    static const QRegularExpression validId("\\A[A-Za-z0-9_-]+\\z");
    if (!validId.match(avatarId).hasMatch())
        return std::nullopt;

    // There is one directory per VRChat account: use the latest file.
    QFileInfo latest;
    for (const QString &directory : vrchatDataDirectories()) {
        const QDir osc(directory + "/OSC");
        for (const QString &user :
             osc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QFileInfo file(
                osc.filePath(user + "/Avatars/" + avatarId + ".json"));
            if (file.isFile() &&
                (!latest.isFile() ||
                 file.lastModified() > latest.lastModified()))
                latest = file;
        }
    }
    if (!latest.isFile())
        return std::nullopt;

    QFile file(latest.filePath());
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QByteArray content = file.readAll();
    if (content.startsWith("\xEF\xBB\xBF")) // VRChat writes a UTF-8 BOM
        content.remove(0, 3);
    const QJsonDocument document = QJsonDocument::fromJson(content);
    if (!document.isObject())
        return std::nullopt;

    AvatarConfig config;
    config.name = document["name"].toString();
    for (const QJsonValue &item : document["parameters"].toArray()) {
        const QJsonObject input = item["input"].toObject();
        const QJsonObject output = item["output"].toObject();
        config.parameters.append(
            {item["name"].toString(),
             (output.isEmpty() ? input : output)["type"].toString(),
             !output.isEmpty(), !input.isEmpty()});
    }
    return config;
}
