/*
** NYANIKO PROJECT, 2026
** IPlugin.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <oscpp/client.hpp>
#include <oscpp/server.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

// This header is all a plugin needs: it must not depend on router internals.
// Bump the version whenever anything below changes, so that plugins built
// against an older header are refused instead of crashing the router.
inline constexpr int PluginApiVersion = 1;

// One received OSC message (bundles are already split by the router).
struct PluginMessage
{
    std::uint16_t port = 0; // router input port it was received on
    std::vector<char> data;

    // The returned message points into data: keep this object alive.
    OSCPP::Server::Message message() const
    {
        return OSCPP::Server::Message(
            OSCPP::Server::Packet(data.data(), data.size()));
    }
};

// Access to the router, given to the plugin for the duration of run().
class IPluginContext
{
    public:
        virtual ~IPluginContext() = default;

        // Waits for the next message. Returns false on timeout or stop.
        virtual bool receive(PluginMessage &message,
                             std::chrono::milliseconds timeout) = 0;
        // Sends one OSC packet to every configured output, VRChat included.
        virtual void send(const void *data, std::size_t size) = 0;
        virtual bool stopRequested() const = 0;

        void send(const OSCPP::Client::Packet &packet)
        {
            this->send(packet.data(), packet.size());
        }
};

class IPlugin
{
    public:
        virtual ~IPlugin() = default;

        // Called once, on a thread dedicated to this plugin. Must return soon
        // after context.stopRequested() becomes true.
        virtual void run(IPluginContext &context) = 0;
};

#ifdef _WIN32
#define MEGA_OSC_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
#define MEGA_OSC_PLUGIN_EXPORT \
    extern "C" __attribute__((visibility("default")))
#endif

// Put this once in a plugin's .cpp to export its IPlugin implementation.
#define MEGA_OSC_PLUGIN(PluginClass)                                       \
    MEGA_OSC_PLUGIN_EXPORT int megaOscPluginApiVersion()                   \
    {                                                                      \
        return PluginApiVersion;                                           \
    }                                                                      \
    MEGA_OSC_PLUGIN_EXPORT IPlugin *megaOscPluginCreate()                  \
    {                                                                      \
        return new PluginClass();                                          \
    }                                                                      \
    MEGA_OSC_PLUGIN_EXPORT void megaOscPluginDestroy(IPlugin *plugin)      \
    {                                                                      \
        delete plugin;                                                     \
    }
