/*
** NYANIKO PROJECT, 2026
** RoutingPage.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../Config/RouterConfig.hpp"

#include <QWidget>

#include <functional>

class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;

// Edits the inlets, the outlets and the VRChat connection.
class RoutingPage : public QWidget
{
    public:
        // apply is called with the edited configuration. It returns whether
        // the configuration is now in use.
        RoutingPage(const RouterConfig &config,
                    std::function<bool(const RouterConfig &)> apply,
                    std::function<void(const QString &)> showError);

    private:
        QTableWidget *_inputs;
        QTableWidget *_outputs;
        QLineEdit *_vrchatHost;
        QSpinBox *_vrchatOutputPort;
        QSpinBox *_vrchatInputPort;
        QPushButton *_applyButton;

        QWidget *createEndpointEditor(const QString &title,
                                      const QString &hostLabel,
                                      const QString &defaultName,
                                      const QString &defaultHost,
                                      const std::vector<RouterEndpoint> &list,
                                      QTableWidget *&table);
        void markChanged();
        RouterConfig editedConfig() const;
};
