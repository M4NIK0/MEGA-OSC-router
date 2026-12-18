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
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace
{
    // Libraries of other platforms are tried as well, so that they are reported
    // as failing to load instead of being silently ignored.
    bool isLibrary(const std::filesystem::path &path)
    {
        const std::filesystem::path extension = path.extension();
        return extension == ".so" || extension == ".dll" ||
               extension == ".dylib";
    }

    // A plugin too slow to keep up loses its oldest messages rather than
    // blocking the router or growing without limit.
    constexpr std::size_t MaxQueuedMessages = 1024;

    class PluginContext : public IPluginContext
    {
        public:
            explicit PluginContext(Server &server) : _server(server) {}

            void requestStop()
            {
                {
                    const std::lock_guard lock(this->_mutex);
                    this->_stopRequested.store(true);
                }
                this->_messageReady.notify_all();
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
                    lock, timeout, [this]() {
                        return this->_stopRequested.load() ||
                               !this->_messages.empty();
                    });
                if (!ready || this->_stopRequested.load())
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
                return this->_stopRequested.load();
            }

        private:
            Server &_server;
            std::atomic<bool> _stopRequested = false;
            std::mutex _mutex;
            std::condition_variable _messageReady;
            std::deque<PluginMessage> _messages;
    };
}

class PluginManager::Plugin
{
    public:
        Plugin(Server &server, const std::filesystem::path &path)
            : _name(path.stem().string()), _library(path),
              _instance(nullptr, nullptr), _context(server)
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

            this->_thread =
                std::thread([this, &server]() { this->run(server); });
        }

        ~Plugin()
        {
            this->requestStop();
            this->_thread.join();
        }

        void requestStop()
        {
            this->_context.requestStop();
        }

        PluginStatus::State state() const
        {
            const std::lock_guard lock(this->_stateMutex);
            return this->_state;
        }

        std::string error() const
        {
            const std::lock_guard lock(this->_stateMutex);
            return this->_error;
        }

    private:
        // Once the thread has been joined, members are destroyed in reverse
        // order: the instance is deleted before its code is unloaded.
        std::string _name;
        SharedLibrary _library;
        std::unique_ptr<IPlugin, void (*)(IPlugin *)> _instance;
        PluginContext _context;
        mutable std::mutex _stateMutex;
        PluginStatus::State _state = PluginStatus::State::Running;
        std::string _error;
        // Not a std::jthread, which Apple's standard library lacks.
        std::thread _thread;

        void setState(PluginStatus::State state, std::string error = {})
        {
            const std::lock_guard lock(this->_stateMutex);
            this->_state = state;
            this->_error = std::move(error);
        }

        void run(Server &server)
        {
            const Server::BindingId binding = server.bindAll(
                "/", [this](std::uint16_t port,
                            const OSCPP::Server::Packet &packet) {
                    this->_context.push(port, packet);
                });

            // An exception leaving a thread would terminate the whole router.
            try {
                this->_instance->run(this->_context);
                this->setState(PluginStatus::State::Stopped);
            } catch (const std::exception &error) {
                std::cerr << "Plugin '" << this->_name
                          << "' failed: " << error.what() << '\n';
                this->setState(PluginStatus::State::Crashed, error.what());
            } catch (...) {
                std::cerr << "Plugin '" << this->_name << "' failed\n";
                this->setState(PluginStatus::State::Crashed, "unknown error");
            }
            server.unbind(binding);
        }
};

PluginManager::PluginManager(Server &server) : _server(server) {}

PluginManager::~PluginManager()
{
    // Signal all of them before joining any, so that they stop in parallel.
    for (const auto &entry : this->_plugins) {
        if (entry.plugin)
            entry.plugin->requestStop();
    }
}

void PluginManager::load(const std::filesystem::path &path)
{
    try {
        auto plugin = std::make_unique<Plugin>(this->_server, path);
        this->_plugins.push_back({path, std::move(plugin), {}});
    } catch (const std::exception &error) {
        this->_plugins.push_back({path, nullptr, error.what()});
        throw;
    }
    std::cout << "Loaded plugin " << path.filename().string() << std::endl;
}

void PluginManager::loadDirectory(const std::filesystem::path &directory)
{
    if (!std::filesystem::is_directory(directory))
        return;

    std::vector<std::filesystem::path> paths;
    for (const auto &entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_regular_file() && isLibrary(entry.path()))
            paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());

    for (const auto &path : paths) {
        try {
            this->load(path);
        } catch (const std::exception &error) {
            std::cerr << "Could not load plugin " << path.filename().string()
                      << ": " << error.what() << '\n';
        }
    }
}

std::vector<PluginStatus> PluginManager::statuses() const
{
    std::vector<PluginStatus> result;
    for (const auto &entry : this->_plugins) {
        if (entry.plugin)
            result.push_back({entry.path, entry.plugin->state(),
                              entry.plugin->error()});
        else
            result.push_back({entry.path, PluginStatus::State::NotLoaded,
                              entry.error});
    }
    return result;
}
