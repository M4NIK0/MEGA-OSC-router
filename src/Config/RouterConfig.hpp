/*
** EPITECH PROJECT, 2026
** RouterConfig.hpp
** File description:
** MEGA-OSC-router
*/

#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct RouterEndpoint
{
    std::string name;
    std::uint16_t port;
    std::string host;
};

struct VRChatConfig
{
    std::uint16_t inputPort;
    std::uint16_t outputPort;
    std::string host;
};

struct RouterConfig
{
    std::vector<RouterEndpoint> inputs;
    std::vector<RouterEndpoint> outputs;
    VRChatConfig vrchat;
};

RouterConfig loadRouterConfig(const std::string &path);
