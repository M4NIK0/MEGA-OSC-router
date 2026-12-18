/*
** NYANIKO PROJECT, 2026
** VRChatMonitor.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include "../Router/Router.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>

using ParameterValue = std::variant<bool, std::int32_t, float>;

// Collects the avatar changes and parameter values sent by VRChat.
// The router must outlive the monitor.
class VRChatMonitor
{
    public:
        struct Updates
        {
            // Set if the avatar changed; parameters are then those received
            // since that change.
            std::optional<std::string> avatarId;
            std::unordered_map<std::string, ParameterValue> parameters;
        };

        explicit VRChatMonitor(Router &router);
        ~VRChatMonitor();

        VRChatMonitor(const VRChatMonitor &) = delete;
        VRChatMonitor &operator=(const VRChatMonitor &) = delete;

        // Returns what happened since the last call. VRChat can send hundreds
        // of messages per second: polling merges them into one update.
        Updates takeUpdates();

    private:
        Router &_router;
        std::mutex _mutex;
        Updates _updates;
        Server::BindingId _binding;

        void receive(const OSCPP::Server::Packet &packet);
};
