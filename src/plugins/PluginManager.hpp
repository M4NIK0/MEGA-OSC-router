/*
** NYANIKO PROJECT, 2026
** PluginManager.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../OSC/Server.hpp"

#include <filesystem>
#include <memory>
#include <vector>

// Loads plugins and runs each of them in its own thread.
// The server must outlive the manager.
class PluginManager
{
    public:
        explicit PluginManager(Server &server);
        // Asks every plugin to stop, waits for them, then unloads them.
        ~PluginManager();

        PluginManager(const PluginManager &) = delete;
        PluginManager &operator=(const PluginManager &) = delete;

        // Can be called while the server is listening.
        void load(const std::filesystem::path &path);
        // Loads every shared library of a directory. A plugin that fails to
        // load is reported and skipped.
        void loadDirectory(const std::filesystem::path &directory);

    private:
        class Plugin;

        Server &_server;
        std::vector<std::unique_ptr<Plugin>> _plugins;
};
