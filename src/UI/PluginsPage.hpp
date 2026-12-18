/*
** NYANIKO PROJECT, 2026
** PluginsPage.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../plugins/PluginManager.hpp"

#include <QWidget>

#include <vector>

class QLabel;
class QTableWidget;

// Lists the plugins found at startup, with those that failed in red.
class PluginsPage : public QWidget
{
    public:
        // The manager must outlive the page.
        explicit PluginsPage(const PluginManager &plugins);

    private:
        const PluginManager &_plugins;
        QLabel *_summary;
        QTableWidget *_table;
        std::vector<PluginStatus> _statuses;
        bool _dark = false; // theme for which the rows were colored

        void refresh();
};
