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
#include <shared_mutex>
#include <string>
#include <vector>

class Server
{
    public:
        using Handler =
            std::function<void(std::uint16_t, const OSCPP::Server::Packet &)>;
        using BindingId = std::uint64_t;

        Server();
        ~Server();

        Server(const Server &) = delete;
        Server &operator=(const Server &) = delete;

        void addListener(std::uint16_t port,
                         std::string ipAddress = "127.0.0.1");
        void addForwardTarget(std::uint16_t port, std::string host,
                              std::vector<std::uint16_t> ignoredInputPorts = {});

        // Bindings may be added and removed from any thread while listening,
        // but not from inside a handler. Handlers run on the listen() thread.
        BindingId bind(std::uint16_t port, std::string addressPrefix,
                       Handler handler);
        // Same as bind(), for messages received on any listener.
        BindingId bindAll(std::string addressPrefix, Handler handler);
        // Once this returns, the handler is not running and never will again.
        void unbind(BindingId id);

        // Sends a packet to every forward target. Thread-safe as long as all
        // targets have been added beforehand.
        void send(const void *data, std::size_t size) const;

        // Blocks until stop() is called.
        void listen() const;
        // Safe to call from any thread and from a signal handler.
        void stop();

    private:
        struct Listener
        {
            std::string ipAddress;
            std::intptr_t socket;
            std::uint16_t port;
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
            std::string host;
            std::uint32_t ipv4Address;
            std::uint16_t port;
            std::vector<std::uint16_t> ignoredInputPorts;
        };

        std::vector<Listener> listeners;
        std::vector<Binding> bindings;
        BindingId nextBindingId = 0;
        mutable std::shared_mutex bindingsMutex;
        std::vector<ForwardTarget> forwardTargets;
        std::intptr_t sendSocket;
        std::atomic<bool> stopRequested = false;

        static constexpr std::uint16_t AnyPort = 0;

        BindingId addBinding(std::uint16_t port, std::string addressPrefix,
                             Handler handler);
        void sendTo(const ForwardTarget &target, const void *data,
                    std::size_t size) const;
        void dispatchPacket(std::uint16_t port,
                            const OSCPP::Server::Packet &packet) const;
};
