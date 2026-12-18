/*
** NYANIKO PROJECT, 2026
** ParametersPage.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../VRChat/VRChatMonitor.hpp"

#include <QElapsedTimer>
#include <QHash>
#include <QStandardItemModel>
#include <QString>
#include <QWidget>

class QLabel;

// Lists the parameters of the current VRChat avatar with their live values.
class ParametersPage : public QWidget
{
    public:
        explicit ParametersPage(Router &router);

    private:
        VRChatMonitor _monitor;
        QStandardItemModel _model;
        QHash<QString, int> _rows; // parameter name to row in the model
        QLabel *_avatarLabel;
        QString _avatarId;
        bool _avatarConfirmed = false; // false if remembered from last run
        bool _configLoaded = false;
        QElapsedTimer _lastLoadAttempt;

        void refresh();
        void setAvatar(const QString &avatarId);
        void loadParameters();
        void updateLabel(const QString &avatarName = {});
        int rowOf(const QString &name);
        void setValue(const QString &name, const ParameterValue &value);
};
