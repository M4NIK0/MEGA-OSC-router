#include <exception>
#include <iostream>
#include <utility>

#include "Config/RouterConfig.hpp"
#include "OSC/Server.hpp"

namespace
{
    Server::Handler moduleHandler(std::string moduleName)
    {
        return [moduleName = std::move(moduleName)](
                   std::uint16_t port, const OSCPP::Server::Packet &packet) {
            const OSCPP::Server::Message message(packet);
            std::cout << '[' << moduleName << "] port " << port << ": "
                      << message.address() << '\n';
        };
    }
}

int main(int argc, char *argv[])
{
    try {
        const std::string configPath = argc > 1 ? argv[1] : "config.cfg";
        const RouterConfig config = loadRouterConfig(configPath);

        Server router;
        for (const auto &input : config.inputs) {
            router.addListener(input.port, input.host);
            router.bind(input.port, "/", moduleHandler(input.name));
        }
        router.addListener(config.vrchat.inputPort, "0.0.0.0");
        router.bind(config.vrchat.inputPort, "/", moduleHandler("VRChat"));

        for (const auto &output : config.outputs)
            router.addForwardTarget(output.port, output.host);
        router.addForwardTarget(config.vrchat.outputPort, config.vrchat.host,
                                {config.vrchat.inputPort});

        router.listen();
    } catch (const std::exception &error) {
        std::cerr << "OSC error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
