/*
** NYANIKO PROJECT, 2026
** MainWindow.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../Config/RouterConfig.hpp"
#include "../Router/Router.hpp"

#include <QMainWindow>

#include <string>

class QLabel;

class MainWindow : public QMainWindow
{
    public:
        // The router must outlive the window.
        MainWindow(Router &router, const RouterConfig &config,
                   std::string configPath);

    private:
        Router &_router;
        std::string _configPath;
        QLabel *_status;

        bool applyConfig(const RouterConfig &config, bool save);
        void showError(const QString &message);
};
