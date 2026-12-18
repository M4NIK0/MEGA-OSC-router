/*
** NYANIKO PROJECT, 2026
** PluginManager.cpp
** File description:
** MEGA-OSC-router
*/

#include "PluginManager.hpp"

#include "IPlugin.hpp"
#include "SharedLibrary.hpp"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <exception>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>

namespace
{
#if defined(_WIN32)
    constexpr const char *LibraryExtension = ".dll";
#elif defined(__APPLE__)
    constexpr const char *LibraryExtension = ".dylib";
#else
    constexpr const char *LibraryExtension = ".so";
#endif

    // A plugin too slow to keep up loses its oldest messages rather than
    // blocking the router or growing without limit.
    constexpr std::size_t MaxQueuedMessages = 1024;

    class PluginContext : public IPluginContext
    {
        public:
            PluginContext(Server &server, std::stop_token stopToken)
                : _server(server), _stopToken(std::move(stopToken))
            {
            }

            void push(std::uint16_t port, const OSCPP::Server::Packet &packet)
            {
                const auto *data = static_cast<const char *>(packet.data());
                PluginMessage message{port, {data, data + packet.size()}};
                {
                    const std::lock_guard lock(this->_mutex);
                    if (this->_messages.size() >= MaxQueuedMessages)
                        this->_messages.pop_front();
                    this->_messages.push_back(std::move(message));
                }
                this->_messageReady.notify_one();
            }

            bool receive(PluginMessage &message,
                         std::chrono::milliseconds timeout) override
            {
                std::unique_lock lock(this->_mutex);
                const bool ready = this->_messageReady.wait_for(
                    lock, this->_stopToken, timeout,
                    [this]() { return !this->_messages.empty(); });
                if (!ready || this->_stopToken.stop_requested())
                    return false;
                message = std::move(this->_messages.front());
                this->_messages.pop_front();
                return true;
            }

            void send(const void *data, std::size_t size) override
            {
                this->_server.send(data, size);
            }

            bool stopRequested() const override
            {
                return this->_stopToken.stop_requested();
            }

        private:
            Server &_server;
            std::stop_token _stopToken;
            std::mutex _mutex;
            std::condition_variable_any _messageReady;
            std::deque<PluginMessage> _messages;
    };
}

class PluginManager::Plugin
{
    public:
        Plugin(Server &server, const std::filesystem::path &path)
            : _name(path.stem().string()), _library(path),
              _instance(nullptr, nullptr)
        {
            const int version =
                this->_library.get<int()>("megaOscPluginApiVersion")();
            if (version != PluginApiVersion)
                throw std::runtime_error(
                    "built for plugin API " + std::to_string(version) +
                    ", router uses " + std::to_string(PluginApiVersion));

            auto *create =
                this->_library.get<IPlugin *()>("megaOscPluginCreate");
            auto *destroy =
                this->_library.get<void(IPlugin *)>("megaOscPluginDestroy");
            this->_instance = {create(), destroy};

            this->_thread = std::jthread(
                [this, &server](std::stop_token stopToken) {
                    this->run(server, std::move(stopToken));
                });
        }

        void requestStop()
        {
            this->_thread.request_stop();
        }

    private:
        // Destroyed in reverse order: the thread is joined first, then the
        // instance is deleted, and only then is its code unloaded.
        std::string _name;
        SharedLibrary _library;
        std::unique_ptr<IPlugin, void (*)(IPlugin *)> _instance;
        std::jthread _thread;

        void run(Server &server, std::stop_token stopToken)
        {
            PluginContext context(server, std::move(stopToken));
            const Server::BindingId binding = server.bindAll(
                "/", [&context](std::uint16_t port,
                                const OSCPP::Server::Packet &packet) {
                    context.push(port, packet);
                });

            // An exception leaving a thread would terminate the whole router.
            try {
                this->_instance->run(context);
            } catch (const std::exception &error) {
                std::cerr << "Plugin '" << this->_name
                          << "' failed: " << error.what() << '\n';
            } catch (...) {
                std::cerr << "Plugin '" << this->_name << "' failed\n";
            }
            server.unbind(binding);
        }
};

PluginManager::PluginManager(Server &server) : _server(server) {}

PluginManager::~PluginManager()
{
    // Signal all of them before joining any, so that they stop in parallel.
    for (const auto &plugin : this->_plugins)
        plugin->requestStop();
}

void PluginManager::load(const std::filesystem::path &path)
{
    this->_plugins.push_back(std::make_unique<Plugin>(this->_server, path));
    std::cout << "Loaded plugin " << path.string() << std::endl;
}

void PluginManager::loadDirectory(const std::filesystem::path &directory)
{
    if (!std::filesystem::is_directory(directory))
        return;

    std::vector<std::filesystem::path> paths;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_regular_file() &&
            entry.path().extension() == LibraryExtension)
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());

    for (const auto &path : paths) {
        try {
            this->load(path);
        } catch (const std::exception &error) {
            std::cerr << "Could not load plugin " << path.string() << ": "
                      << error.what() << '\n';
        }
    }
}
