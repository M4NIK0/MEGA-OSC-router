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
#include <string>
#include <vector>

struct PluginStatus
{
    enum class State
    {
        Running,
        Stopped,
        Crashed,
        NotLoaded
    };

    std::filesystem::path path;
    State state;
    std::string error; // only if crashed

    bool operator==(const PluginStatus &) const = default;
};


class PluginManager
{
    public:
        explicit PluginManager(Server &server);
        ~PluginManager();

        PluginManager(const PluginManager &) = delete;
        PluginManager &operator=(const PluginManager &) = delete;

        // Can be called while the server is listening. A plugin that fails to
        // load still appears in statuses().
        void load(const std::filesystem::path &path);
        // Loads every shared library of a directory. A plugin that fails to
        // load is reported and skipped.
        void loadDirectory(const std::filesystem::path &directory);
        // Every plugin found so far. Call it from the thread that loads them.
        std::vector<PluginStatus> statuses() const;

    private:
        class Plugin;

        struct Entry
        {
            std::filesystem::path path;
            std::unique_ptr<Plugin> plugin; // null if it could not be loaded
            std::string error;
        };

        Server &_server;
        std::vector<Entry> _plugins;
};
