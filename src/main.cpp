#include <atomic>
#include <csignal>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

#include "Config/RouterConfig.hpp"
#include "OSC/Server.hpp"
#include "plugins/PluginManager.hpp"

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

    std::atomic<Server *> runningServer = nullptr;

    void handleStopSignal(int signal)
    {
        std::signal(signal, SIG_DFL);
        if (Server *server = runningServer.load())
            server->stop();
    }

    std::filesystem::path executableDirectory(const char *programName)
    {
#if defined(_WIN32)
        (void)programName;
        wchar_t path[MAX_PATH];
        const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        return std::filesystem::path(path, path + length).parent_path();
#elif defined(__linux__)
        (void)programName;
        return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#else
        return std::filesystem::absolute(programName).parent_path();
#endif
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

        runningServer.store(&router);
        std::signal(SIGINT, handleStopSignal);
        std::signal(SIGTERM, handleStopSignal);

        PluginManager plugins(router);
        plugins.loadDirectory(executableDirectory(argv[0]) / "plugins");

        router.listen();

        std::signal(SIGINT, SIG_DFL);
        std::signal(SIGTERM, SIG_DFL);
        runningServer.store(nullptr);
    } catch (const std::exception &error) {
        std::cerr << "OSC error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
