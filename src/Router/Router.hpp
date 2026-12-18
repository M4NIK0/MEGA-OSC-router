/*
** NYANIKO PROJECT, 2026
** Router.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../Config/RouterConfig.hpp"
#include "../OSC/Server.hpp"
#include "../plugins/PluginManager.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

// Runs the OSC server on its own thread, along with the plugins.
class Router
{
    public:
        Router();
        ~Router();

        Router(const Router &) = delete;
        Router &operator=(const Router &) = delete;

        // Starts routing, or switches to another configuration without
        // restarting the plugins. Throws and keeps the previous configuration
        // if the new one cannot be used.
        void apply(const RouterConfig &config);
        void loadPlugins(const std::filesystem::path &directory);

        bool running() const { return this->_running.load(); }
        // Port on which VRChat messages are received.
        std::uint16_t vrchatPort() const { return this->_vrchatPort.load(); }
        const PluginManager &plugins() const { return this->_plugins; }
        Server &server() { return this->_server; }

    private:
        Server _server;
        std::mutex _namesMutex;
        std::unordered_map<std::uint16_t, std::string> _inputNames;
        std::atomic<std::uint16_t> _vrchatPort = 0;
        std::atomic<bool> _running = false;
        std::thread _thread;
        PluginManager _plugins; // stopped before the server is destroyed

        void logMessage(std::uint16_t port,
                        const OSCPP::Server::Packet &packet);
};
