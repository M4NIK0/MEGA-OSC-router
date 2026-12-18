/*
** NYANIKO PROJECT, 2026
** Server.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <oscpp/server.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <vector>

class Server
{
    public:
        using Handler =
            std::function<void(std::uint16_t, const OSCPP::Server::Packet &)>;
        using BindingId = std::uint64_t;

        struct ListenerConfig
        {
            std::uint16_t port;
            std::string ipAddress;

            bool operator==(const ListenerConfig &) const = default;
        };

        struct TargetConfig
        {
            std::uint16_t port;
            std::string host;
            std::vector<std::uint16_t> ignoredInputPorts = {};
        };

        Server();
        ~Server();

        Server(const Server &) = delete;
        Server &operator=(const Server &) = delete;

        // Replaces every listener and forward target. May be called while
        // listening, but not from inside a handler. Listeners present in both
        // the old and new lists stay open. Throws and keeps the previous
        // endpoints if any of the new ones cannot be used.
        void configure(const std::vector<ListenerConfig> &listenerConfigs,
                       const std::vector<TargetConfig> &targetConfigs);

        // Bindings may be added and removed from any thread while listening,
        // but not from inside a handler. Handlers run on the listen() thread.
        BindingId bind(std::uint16_t port, std::string addressPrefix,
                       Handler handler);
        // Same as bind(), for messages received on any listener.
        BindingId bindAll(std::string addressPrefix, Handler handler);
        // Once this returns, the handler is not running and never will again.
        void unbind(BindingId id);

        // Sends a packet to every forward target. Thread-safe. Throws if any
        // target failed, after having tried all of them.
        void send(const void *data, std::size_t size) const;

        // Blocks until stop() is called.
        void listen() const;
        // Safe to call from any thread and from a signal handler.
        void stop();

    private:
        struct Listener
        {
            ListenerConfig config;
            std::intptr_t socket;
        };

        struct Binding
        {
            BindingId id;
            std::uint16_t port; // AnyPort matches every listener
            std::string addressPrefix;
            Handler handler;
        };

        struct ForwardTarget
        {
            TargetConfig config;
            std::uint32_t ipv4Address;
        };

        // Held by listen() except between two iterations, see lockListeners().
        mutable std::mutex listenersMutex;
        mutable std::atomic<int> listenersWaiting = 0;
        std::vector<Listener> listeners;
        std::vector<Binding> bindings;
        BindingId nextBindingId = 0;
        mutable std::shared_mutex bindingsMutex;
        mutable std::shared_mutex targetsMutex;
        std::vector<ForwardTarget> forwardTargets;
        std::intptr_t sendSocket;
        std::atomic<bool> stopRequested = false;

        static constexpr std::uint16_t AnyPort = 0;

        static Listener openListener(const ListenerConfig &config);
        static ForwardTarget resolveTarget(const TargetConfig &config);
        std::unique_lock<std::mutex> lockListeners() const;
        BindingId addBinding(std::uint16_t port, std::string addressPrefix,
                             Handler handler);
        void sendTo(const ForwardTarget &target, const void *data,
                    std::size_t size) const;
        void dispatchPacket(std::uint16_t port,
                            const OSCPP::Server::Packet &packet) const;
};
