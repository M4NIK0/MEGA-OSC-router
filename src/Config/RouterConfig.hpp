/*
** NYANIKO PROJECT, 2026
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
    std::uint16_t inputPort = 9001;
    std::uint16_t outputPort = 9000;
    std::string host = "127.0.0.1";
};

struct RouterConfig
{
    std::vector<RouterEndpoint> inputs;
    std::vector<RouterEndpoint> outputs;
    VRChatConfig vrchat;
};

RouterConfig loadRouterConfig(const std::string &path);
// Other settings already present in the file are kept, comments are not.
void saveRouterConfig(const RouterConfig &config, const std::string &path);
