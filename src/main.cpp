#include <QApplication>
#include <QMessageBox>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

#include "Config/RouterConfig.hpp"
#include "Router/Router.hpp"
#include "UI/MainWindow.hpp"

namespace
{
    volatile std::sig_atomic_t stopSignal = 0;

    void handleStopSignal(int signal)
    {
        // A second signal kills the router if a plugin prevents it from exiting.
        std::signal(signal, SIG_DFL);
        stopSignal = 1;
    }

    // Directory that holds the program, its plugins and its config file.
    std::filesystem::path applicationDirectory(const char *programName)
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
        const std::filesystem::path directory =
            std::filesystem::canonical(programName).parent_path();
#ifdef __APPLE__
        const std::filesystem::path bundle =
            directory.parent_path().parent_path();
        if (bundle.extension() == ".app")
            return bundle.parent_path();
#endif
        return directory;
#endif
    }

    // An application started from a file manager can have any working
    // directory, hence the fallback.
    std::string defaultConfigPath(const char *programName)
    {
        const char *name = "config.cfg";
        if (std::filesystem::exists(name))
            return name;
        return (applicationDirectory(programName) / name).string();
    }

    int runHeadless(const std::string &configPath, const char *programName)
    {
        Router router;
        router.apply(loadRouterConfig(configPath));
        router.loadPlugins(applicationDirectory(programName) / "plugins");
        while (!stopSignal && router.running())
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return stopSignal ? 0 : 1;
    }

    int runWithWindow(const std::string &configPath, const char *programName)
    {
        // Without a config file, start from the default VRChat ports.
        RouterConfig config;
        if (std::filesystem::exists(configPath))
            config = loadRouterConfig(configPath);

        Router router;
        MainWindow window(router, config, configPath);
        window.show();
        router.loadPlugins(applicationDirectory(programName) / "plugins");

        QTimer stopTimer;
        QObject::connect(&stopTimer, &QTimer::timeout, []() {
            if (stopSignal)
                QApplication::quit();
        });
        stopTimer.start(std::chrono::milliseconds(100));
        return QApplication::exec();
    }
}

int main(int argc, char *argv[])
{
    const bool headless = std::any_of(argv + 1, argv + argc, [](char *arg) {
        return std::string_view(arg) == "--headless";
    });
    std::signal(SIGINT, handleStopSignal);
    std::signal(SIGTERM, handleStopSignal);

    if (headless) {
        try {
            std::string configPath;
            for (int i = 1; i < argc; ++i) {
                if (std::string_view(argv[i]) != "--headless")
                    configPath = argv[i];
            }
            if (configPath.empty())
                configPath = defaultConfigPath(argv[0]);
            return runHeadless(configPath, argv[0]);
        } catch (const std::exception &error) {
            std::cerr << "OSC error: " << error.what() << '\n';
            return 1;
        }
    }

    QApplication::setStyle("Fusion");
    QApplication app(argc, argv); // removes Qt's own options from argv
    QApplication::setOrganizationName("M4NIK0");
    QApplication::setApplicationName("mega-osc-router");
    try {
        return runWithWindow(
            argc > 1 ? argv[1] : defaultConfigPath(argv[0]), argv[0]);
    } catch (const std::exception &error) {
        std::cerr << "OSC error: " << error.what() << '\n';
        QMessageBox::critical(nullptr, "MEGA OSC router", error.what());
        return 1;
    }
}
