/*
** EPITECH PROJECT, 2026
** Server.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <oscpp/server.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Server
{
    public:
        using Handler =
            std::function<void(std::uint16_t, const OSCPP::Server::Packet &)>;

        Server();
        ~Server();

        Server(const Server &) = delete;
        Server &operator=(const Server &) = delete;

        void addListener(std::uint16_t port,
                         std::string ipAddress = "127.0.0.1");
        void addForwardTarget(std::uint16_t port, std::string host,
                              std::vector<std::uint16_t> ignoredInputPorts = {});
        void bind(std::uint16_t port, std::string addressPrefix,
                  Handler handler);
        void listen() const;

    private:
        struct Listener
        {
            std::string ipAddress;
            std::intptr_t socket;
            std::uint16_t port;
        };

        struct Binding
        {
            std::uint16_t port;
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
        std::vector<ForwardTarget> forwardTargets;
        std::intptr_t sendSocket;

        void dispatchPacket(std::uint16_t port,
                            const OSCPP::Server::Packet &packet) const;
};
