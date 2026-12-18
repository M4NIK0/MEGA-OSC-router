/*
** NYANIKO PROJECT, 2026
** Router.cpp
** File description:
** MEGA-OSC-router
*/

#include "Router.hpp"

#include <exception>
#include <iostream>
#include <utility>
#include <vector>

Router::Router() : _plugins(_server)
{
    this->_server.bindAll("/", [this](std::uint16_t port,
                                      const OSCPP::Server::Packet &packet) {
        this->logMessage(port, packet);
    });
}

Router::~Router()
{
    this->_server.stop();
    if (this->_thread.joinable())
        this->_thread.join();
}

void Router::apply(const RouterConfig &config)
{
    std::vector<Server::ListenerConfig> listeners;
    std::vector<Server::TargetConfig> targets;
    std::unordered_map<std::uint16_t, std::string> names;

    for (const auto &input : config.inputs) {
        listeners.push_back({input.port, input.host});
        names[input.port] = input.name;
    }
    listeners.push_back({config.vrchat.inputPort, "0.0.0.0"});
    names[config.vrchat.inputPort] = "VRChat";

    for (const auto &output : config.outputs)
        targets.push_back({output.port, output.host});
    // Do not send VRChat its own messages back.
    targets.push_back({config.vrchat.outputPort, config.vrchat.host,
                       {config.vrchat.inputPort}});

    this->_server.configure(listeners, targets);
    this->_vrchatPort.store(config.vrchat.inputPort);
    {
        const std::lock_guard lock(this->_namesMutex);
        this->_inputNames = std::move(names);
    }

    if (this->_running.load())
        return;
    if (this->_thread.joinable())
        this->_thread.join();
    this->_running.store(true);
    this->_thread = std::thread([this]() {
        try {
            this->_server.listen();
        } catch (const std::exception &error) {
            std::cerr << "OSC error: " << error.what() << '\n';
        }
        this->_running.store(false);
    });
}

void Router::loadPlugins(const std::filesystem::path &directory)
{
    this->_plugins.loadDirectory(directory);
}

void Router::logMessage(std::uint16_t port,
                        const OSCPP::Server::Packet &packet)
{
    const OSCPP::Server::Message message(packet);
    const std::lock_guard lock(this->_namesMutex);
    const auto name = this->_inputNames.find(port);
    if (name != this->_inputNames.end())
        std::cout << '[' << name->second << "] port " << port << ": "
                  << message.address() << '\n';
}
