/*
** EPITECH PROJECT, 2026
** RouterConfig.cpp
** File description:
** MEGA-OSC-router
*/

#include "RouterConfig.hpp"

#include <libconfig.h++>

#include <limits>
#include <stdexcept>
#include <string>

namespace
{
    std::string requiredString(const libconfig::Setting &setting,
                               const char *field)
    {
        std::string value;
        if (!setting.lookupValue(field, value))
            throw std::runtime_error(std::string("Missing or invalid '") +
                                     field + "' string");
        return value;
    }

    std::uint16_t requiredPort(const libconfig::Setting &setting,
                               const char *field)
    {
        int value = 0;
        if (!setting.lookupValue(field, value) || value < 1 ||
            value > std::numeric_limits<std::uint16_t>::max())
            throw std::runtime_error(std::string("Missing or invalid '") +
                                     field + "' port (expected 1-65535)");
        return static_cast<std::uint16_t>(value);
    }

    std::vector<RouterEndpoint> readEndpoints(
        const libconfig::Setting &root, const char *field)
    {
        if (!root.exists(field))
            throw std::runtime_error(std::string("Missing '") + field + "'");
        const libconfig::Setting &list = root[field];
        if (list.getType() != libconfig::Setting::TypeList &&
            list.getType() != libconfig::Setting::TypeArray)
            throw std::runtime_error(std::string("'") + field +
                                     "' must be a list");

        std::vector<RouterEndpoint> endpoints;
        endpoints.reserve(static_cast<std::size_t>(list.getLength()));
        for (int i = 0; i < list.getLength(); ++i) {
            const libconfig::Setting &item = list[i];
            endpoints.push_back({
                requiredString(item, "name"),
                requiredPort(item, "port"),
                requiredString(item, "host")
            });
        }
        return endpoints;
    }
}

RouterConfig loadRouterConfig(const std::string &path)
{
    libconfig::Config config;
    try {
        config.readFile(path.c_str());
    } catch (const libconfig::FileIOException &) {
        throw std::runtime_error("Could not read config file '" + path + "'");
    } catch (const libconfig::ParseException &error) {
        throw std::runtime_error(
            path + ":" + std::to_string(error.getLine()) + ": " +
            error.getError());
    }

    const libconfig::Setting &root = config.getRoot();
    if (!root.exists("vrc"))
        throw std::runtime_error("Missing 'vrc' configuration");
    const libconfig::Setting &vrc = root["vrc"];

    RouterConfig result{
        readEndpoints(root, "inputs"),
        readEndpoints(root, "outputs"),
        {
            requiredPort(vrc, "input_port"),
            requiredPort(vrc, "output_port"),
            requiredString(vrc, "host")
        }
    };
    if (result.inputs.empty())
        throw std::runtime_error("Configure at least one router input");
    return result;
}
