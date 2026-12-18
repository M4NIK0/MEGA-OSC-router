/*
** NYANIKO PROJECT, 2026
** Server.cpp
** File description:
** MEGA-OSC-router
*/

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static constexpr SocketHandle InvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle InvalidSocket = -1;
#endif

#include "Server.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace
{
    SocketHandle getSocket(std::intptr_t socket)
    {
        return static_cast<SocketHandle>(socket);
    }

    void closeSocket(SocketHandle socket)
    {
#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif
    }

}

Server::Server()
    : sendSocket(-1)
{
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        throw std::runtime_error("WSAStartup failed");
#endif
    const SocketHandle socketFd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socketFd == InvalidSocket) {
#ifdef _WIN32
        WSACleanup();
#endif
        throw std::runtime_error("Could not create UDP forwarding socket");
    }
    sendSocket = static_cast<std::intptr_t>(socketFd);
}

Server::~Server()
{
    for (const auto &listener : listeners)
        closeSocket(getSocket(listener.socket));
    if (sendSocket != -1)
        closeSocket(getSocket(sendSocket));
#ifdef _WIN32
    WSACleanup();
#endif
}

void Server::addListener(std::uint16_t port, std::string ipAddress)
{
    if (port == 0)
        throw std::invalid_argument("OSC listener port must not be zero");
    for (const auto &listener : listeners) {
        if (listener.port == port)
            throw std::invalid_argument("OSC listener port already exists");
    }

    const SocketHandle socketFd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socketFd == InvalidSocket)
        throw std::runtime_error("Could not create UDP socket");

    sockaddr_in localAddress{};
    localAddress.sin_family = AF_INET;
    const int addressResult =
#ifdef _WIN32
        InetPtonA(AF_INET, ipAddress.c_str(), &localAddress.sin_addr);
#else
        inet_pton(AF_INET, ipAddress.c_str(), &localAddress.sin_addr);
#endif
    if (addressResult != 1) {
        closeSocket(socketFd);
        if (addressResult == 0)
            throw std::invalid_argument("Invalid IPv4 listen address: " +
                                        ipAddress);
        throw std::runtime_error("Could not parse IPv4 listen address");
    }
    localAddress.sin_port = htons(port);
    if (::bind(socketFd, reinterpret_cast<const sockaddr *>(&localAddress),
               sizeof(localAddress)) != 0) {
        closeSocket(socketFd);
        throw std::runtime_error("Could not bind OSC listener " + ipAddress +
                                 ":" + std::to_string(port));
    }

    listeners.push_back({std::move(ipAddress),
                         static_cast<std::intptr_t>(socketFd), port});
}

void Server::addForwardTarget(std::uint16_t port, std::string host,
                              std::vector<std::uint16_t> ignoredInputPorts)
{
    if (port == 0)
        throw std::invalid_argument("OSC forward target port must not be zero");
    if (host.empty())
        throw std::invalid_argument("OSC forward target host must not be empty");
    for (const std::uint16_t inputPort : ignoredInputPorts) {
        if (inputPort == 0)
            throw std::invalid_argument("Ignored input port must not be zero");
    }

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo *results = nullptr;
    const std::string service = std::to_string(port);
    const int result = getaddrinfo(host.c_str(), service.c_str(), &hints,
                                   &results);
    if (result != 0)
        throw std::runtime_error("Could not resolve OSC forward target '" +
                                 host + "': " + gai_strerror(result));

    const auto *address =
        reinterpret_cast<const sockaddr_in *>(results->ai_addr);
    const std::uint32_t destinationAddress = address->sin_addr.s_addr;
    freeaddrinfo(results);

    forwardTargets.push_back({std::move(host), destinationAddress, port,
                              std::move(ignoredInputPorts)});
}

Server::BindingId Server::bind(std::uint16_t port, std::string addressPrefix,
                               Handler handler)
{
    for (const auto &listener : listeners) {
        if (listener.port == port)
            return addBinding(port, std::move(addressPrefix),
                              std::move(handler));
    }
    throw std::invalid_argument("OSC binding refers to an unknown port");
}

Server::BindingId Server::bindAll(std::string addressPrefix, Handler handler)
{
    return addBinding(AnyPort, std::move(addressPrefix), std::move(handler));
}

Server::BindingId Server::addBinding(std::uint16_t port,
                                     std::string addressPrefix,
                                     Handler handler)
{
    if (!handler)
        throw std::invalid_argument("OSC binding handler must be callable");

    const std::unique_lock lock(bindingsMutex);
    const BindingId id = nextBindingId++;
    bindings.push_back(
        {id, port, std::move(addressPrefix), std::move(handler)});
    return id;
}

void Server::unbind(BindingId id)
{
    const std::unique_lock lock(bindingsMutex);
    std::erase_if(bindings,
                  [id](const Binding &binding) { return binding.id == id; });
}

void Server::sendTo(const ForwardTarget &target, const void *data,
                    std::size_t size) const
{
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_addr.s_addr = target.ipv4Address;
    destination.sin_port = htons(target.port);
#ifdef _WIN32
    const int sent = sendto(getSocket(sendSocket),
                            static_cast<const char *>(data),
                            static_cast<int>(size), 0,
                            reinterpret_cast<const sockaddr *>(&destination),
                            sizeof(destination));
#else
    const ssize_t sent = sendto(
        getSocket(sendSocket), data, size, 0,
        reinterpret_cast<const sockaddr *>(&destination), sizeof(destination));
#endif
    if (sent < 0 || static_cast<std::size_t>(sent) != size)
        throw std::runtime_error("Could not forward OSC packet to " +
                                 target.host + ":" +
                                 std::to_string(target.port));
}

void Server::send(const void *data, std::size_t size) const
{
    for (const auto &target : forwardTargets)
        sendTo(target, data, size);
}

void Server::stop()
{
    stopRequested.store(true);
}

void Server::dispatchPacket(
    std::uint16_t port, const OSCPP::Server::Packet &packet) const
{
    if (packet.isBundle()) {
        const OSCPP::Server::Bundle bundle(packet);
        OSCPP::Server::PacketStream packets(bundle.packets());
        while (!packets.atEnd())
            dispatchPacket(port, packets.next());
        return;
    }

    const OSCPP::Server::Message message(packet);
    const std::string_view address(message.address());
    for (const auto &binding : bindings) {
        if ((binding.port == AnyPort || binding.port == port) &&
            address.starts_with(binding.addressPrefix))
            binding.handler(port, packet);
    }
}

void Server::listen() const
{
    if (listeners.empty())
        throw std::logic_error("Add at least one OSC listener before listen()");

    std::cout << "Listening for OSC on UDP endpoints";
    for (const auto &listener : listeners)
        std::cout << ' ' << listener.ipAddress << ':' << listener.port;
    std::cout << " (Ctrl+C to stop)" << std::endl;

    std::array<char, 65536> buffer{};
    while (!stopRequested.load()) {
        fd_set readSet;
        FD_ZERO(&readSet);
        SocketHandle largestSocket = 0;
        for (const auto &listener : listeners) {
            const SocketHandle socketFd = getSocket(listener.socket);
            FD_SET(socketFd, &readSet);
            if (socketFd > largestSocket)
                largestSocket = socketFd;
        }
        // Wake up regularly to notice stop().
        timeval timeout{};
        timeout.tv_usec = 200000;
#ifdef _WIN32
        const int ready = select(0, &readSet, nullptr, nullptr, &timeout);
#else
        const int ready = select(largestSocket + 1, &readSet, nullptr, nullptr,
                                 &timeout);
        if (ready < 0 && errno == EINTR)
            continue;
#endif
        if (ready < 0)
            throw std::runtime_error("OSC listener select() failed");

        for (const auto &listener : listeners) {
            const SocketHandle socketFd = getSocket(listener.socket);
            if (!FD_ISSET(socketFd, &readSet))
                continue;

#ifdef _WIN32
            const int received = recvfrom(
                socketFd, buffer.data(), static_cast<int>(buffer.size()), 0,
                nullptr, nullptr);
#else
            const ssize_t received = recvfrom(
                socketFd, buffer.data(), buffer.size(), 0, nullptr, nullptr);
#endif
            if (received < 0)
                throw std::runtime_error("Could not receive OSC packet");

            for (const auto &target : forwardTargets) {
                if (std::find(target.ignoredInputPorts.begin(),
                              target.ignoredInputPorts.end(),
                              listener.port) !=
                    target.ignoredInputPorts.end())
                    continue;

                sendTo(target, buffer.data(),
                       static_cast<std::size_t>(received));
            }

            try {
                const std::shared_lock lock(bindingsMutex);
                dispatchPacket(
                    listener.port,
                    OSCPP::Server::Packet(
                        buffer.data(), static_cast<std::size_t>(received)));
            } catch (const OSCPP::Error &error) {
                std::cerr << "Ignoring invalid OSC packet on port "
                          << listener.port << ": " << error.what() << '\n';
            }
        }
    }
}
