/*
** NYANIKO PROJECT, 2026
** MainWindow.cpp
** File description:
** MEGA-OSC-router
*/

#include "MainWindow.hpp"

#include "ParametersPage.hpp"
#include "PluginsPage.hpp"
#include "RoutingPage.hpp"
#include "Theme.hpp"

#include <QCheckBox>
#include <QGuiApplication>
#include <QLabel>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QStyleHints>
#include <QTabWidget>
#include <QTimer>

#include <chrono>
#include <exception>
#include <utility>

namespace
{
    constexpr const char *DarkThemeSetting = "darkTheme";
}

MainWindow::MainWindow(Router &router, const RouterConfig &config,
                       std::string configPath)
    : _router(router), _configPath(std::move(configPath)), _status(new QLabel)
{
    this->setWindowTitle("MEGA OSC router");
    this->resize(860, 560);

    const bool systemIsDark =
        QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    const bool dark =
        QSettings().value(DarkThemeSetting, systemIsDark).toBool();
    applyTheme(dark);
    auto *darkTheme = new QCheckBox("Dark theme");
    darkTheme->setChecked(dark);
    connect(darkTheme, &QCheckBox::toggled, this, [](bool checked) {
        applyTheme(checked);
        QSettings().setValue(DarkThemeSetting, checked);
    });

    auto *tabs = new QTabWidget;
    tabs->setDocumentMode(true);
    tabs->addTab(new RoutingPage(
                     config,
                     [this](const RouterConfig &edited) {
                         return this->applyConfig(edited, true);
                     },
                     [this](const QString &error) { this->showError(error); }),
                 "Routing");
    tabs->addTab(new ParametersPage(router), "VRChat parameters");
    tabs->addTab(new PluginsPage(router.plugins()), "Plugins");
    this->setCentralWidget(tabs);

    this->statusBar()->addWidget(this->_status);
    this->statusBar()->addPermanentWidget(darkTheme);
    auto *timer = new QTimer(this);
    const auto updateStatus = [this]() {
        this->_status->setText(this->_router.running() ? "Router running"
                                                       : "Router stopped");
    };
    connect(timer, &QTimer::timeout, this, updateStatus);
    timer->start(std::chrono::milliseconds(500));

    // Once the window is shown, so that errors appear on top of it.
    QTimer::singleShot(0, this, [this, config, updateStatus]() {
        this->applyConfig(config, false);
        updateStatus();
    });
}

bool MainWindow::applyConfig(const RouterConfig &config, bool save)
{
    try {
        this->_router.apply(config);
        if (save)
            saveRouterConfig(config, this->_configPath);
        return true;
    } catch (const std::exception &error) {
        this->showError(error.what());
        return false;
    }
}

void MainWindow::showError(const QString &message)
{
    QMessageBox::warning(this, "MEGA OSC router", message);
}
