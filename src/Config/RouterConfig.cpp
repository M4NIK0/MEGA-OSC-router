/*
** NYANIKO PROJECT, 2026
** RouterConfig.cpp
** File description:
** MEGA-OSC-router
*/

#include "RouterConfig.hpp"

#include <libconfig.h++>

#include <filesystem>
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

    libconfig::Setting &replaceSetting(libconfig::Setting &root,
                                       const char *field,
                                       libconfig::Setting::Type type)
    {
        if (root.exists(field))
            root.remove(field);
        return root.add(field, type);
    }

    void writeEndpoints(libconfig::Setting &root, const char *field,
                        const std::vector<RouterEndpoint> &endpoints)
    {
        libconfig::Setting &list =
            replaceSetting(root, field, libconfig::Setting::TypeList);
        for (const auto &endpoint : endpoints) {
            libconfig::Setting &item =
                list.add(libconfig::Setting::TypeGroup);
            item.add("name", libconfig::Setting::TypeString) = endpoint.name;
            item.add("port", libconfig::Setting::TypeInt) =
                static_cast<int>(endpoint.port);
            item.add("host", libconfig::Setting::TypeString) = endpoint.host;
        }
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

    return {
        readEndpoints(root, "inputs"),
        readEndpoints(root, "outputs"),
        {
            requiredPort(vrc, "input_port"),
            requiredPort(vrc, "output_port"),
            requiredString(vrc, "host")
        }
    };
}

void saveRouterConfig(const RouterConfig &config, const std::string &path)
{
    try {
        libconfig::Config file;
        if (std::filesystem::exists(path))
            file.readFile(path.c_str());

        libconfig::Setting &root = file.getRoot();
        writeEndpoints(root, "inputs", config.inputs);
        writeEndpoints(root, "outputs", config.outputs);
        libconfig::Setting &vrc =
            replaceSetting(root, "vrc", libconfig::Setting::TypeGroup);
        vrc.add("input_port", libconfig::Setting::TypeInt) =
            static_cast<int>(config.vrchat.inputPort);
        vrc.add("output_port", libconfig::Setting::TypeInt) =
            static_cast<int>(config.vrchat.outputPort);
        vrc.add("host", libconfig::Setting::TypeString) = config.vrchat.host;

        // Written aside first so that a failure cannot truncate the config.
        const std::string temporaryPath = path + ".tmp";
        file.writeFile(temporaryPath.c_str());
        std::filesystem::rename(temporaryPath, path);
    } catch (const std::exception &error) {
        throw std::runtime_error("Could not write config file '" + path +
                                 "': " + error.what());
    }
}
