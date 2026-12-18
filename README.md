# MEGA OSC router

This project aims to give a fully supported OSC router including modules to include and manage internally OSC integrations (for VRChat or others) through plugins loaded and started at any point during runtime.

## Configure and build

libconfig and the header-only OSCPP library are downloaded automatically by CPM. Qt 6.5 or newer must
be installed separately because Qt does not support being embedded as a normal
CPM subdirectory:

```sh
cmake -S . -B build
cmake --build build
```

The router opens a window with three tabs:

- **Routing** edits the inlets, the outlets and the VRChat connection. "Apply
  and save" switches to them without restarting the plugins, then writes the
  config file (other settings in it are kept, comments are not).
- **VRChat parameters** lists the parameters of the current avatar with their
  live values. The list comes from the file VRChat writes for each avatar when
  OSC is enabled, so VRChat must run on the same computer; otherwise only the
  parameters it sends are shown. VRChat announces the avatar only when it
  changes: until then, the last known one is shown.
- **Plugins** lists the libraries found in the `plugins` directory. Those that
  could not be loaded, or that crashed, are in red with the error.

Use `--headless` to run without a window.

The router loads `config.cfg` at startup, from the working directory or else
from next to the executable (next to the `.app` on macOS); pass another config
path as a command-line argument. The example config has separate `inputs`,
`outputs`, and `vrc` sections. Each input's `host` is the local IPv4 interface
to bind (`127.0.0.1` for local traffic only, `0.0.0.0` for all interfaces).
Without a config file, the window starts with the default VRChat ports only.
Every received packet is forwarded unchanged to each configured output.

The `vrc.input_port` is bound on `0.0.0.0`; packets received on that port are
not forwarded to the configured VRChat output, preventing echo loops. They
remain eligible for other outputs and local module callbacks. `vrc.host` is
the VRChat destination host. In `config.cfg`, use libconfig's JSON-like syntax
(assignments end with semicolons and lists use parentheses), not strict JSON.
The installed libconfig++ development library is required to build.

The current example logs packets under each input name. Module callbacks are
registered through `Server::bind` and receive the input port plus the OSCPP
packet. Install libconfig++ development files before configuring CMake (for
example, `libconfig++-dev` on Debian/Ubuntu).

VRChat's OSC interface uses ordinary UDP, not ENet. ENet adds its own protocol
and handshake, so an ENet peer cannot communicate with VRChat's OSC endpoint.
ENet remains available for connections between applications that both
explicitly use ENet.

CPM.cmake is downloaded automatically into the build directory during the
first configure. It is kept separate from Qt because compiling Qt from source
through CPM is unnecessarily expensive; Qt is consumed through CMake's
standard `find_package(Qt6 ...)` integration.

## Plugins

Plugins are shared libraries loaded at startup from the `plugins` directory
next to the executable (next to the `.app` on macOS). Each one implements `IPlugin::run`, which the router
calls once on a thread dedicated to the plugin:

```cpp
#include <IPlugin.hpp>

class MyPlugin : public IPlugin
{
    public:
        void run(IPluginContext &context) override
        {
            PluginMessage received;

            while (!context.stopRequested()) {
                if (!context.receive(received, std::chrono::seconds(1)))
                    continue;
                // received.port, received.message().address(), .args()...

                OSCPP::Client::StaticPacket<64> packet;
                packet.openMessage("/my/address", 1).int32(1).closeMessage();
                context.send(packet);
            }
        }
};

MEGA_OSC_PLUGIN(MyPlugin)
```

Build it by adding this to `CMakeLists.txt`:

```cmake
mega_osc_add_plugin(my-plugin plugins/my-plugin/MyPlugin.cpp)
```

`receive` returns the messages received on every router input, VRChat included.
`send` goes through the router's socket to every configured output, VRChat
included. A plugin that falls more than 1024 messages behind loses the oldest
ones. `run` must return once `stopRequested()` is true, otherwise the router
cannot exit on Ctrl+C (a second Ctrl+C forces it). Build plugins with the same
compiler and settings as the router. See `plugins/example` for a working
plugin, which answers `/example/ping` with `/example/pong`.

## Create a distributable package

The install tree includes Qt runtime libraries and plugins when the Qt
deployment API is available. CPack then creates archives containing the
executable and its required libraries:

```sh
cmake --install build --prefix build/install
cd build
cpack
```

The packages include the example plugin and `config.cfg.example` as
`config.cfg`. The default generators produce `.tar.gz` and `.zip` packages. Select a
specific generator with `cpack -G TGZ` or `cpack -G ZIP`.

## Releases

Pushing a version tag makes GitHub Actions build the packages for Linux
(x86_64), Windows (x86_64) and macOS (Apple Silicon), then publish them as a
GitHub release:

```sh
git tag v0.1.0
git push origin v0.1.0
```

Pull requests build the packages without publishing them. Each package must
start and load the example plugin for the build to pass.

Extract a package and run `bin/mega-osc-router` (Linux, Windows) or
`mega-osc-router.app` (macOS). Keep your own `config.cfg` when updating. Linux
needs glibc 2.35 or newer and the XCB libraries (`libxcb-cursor0` on
Debian/Ubuntu). The macOS application is not notarized: allow it to run with
`xattr -dr com.apple.quarantine <extracted directory>`.

The `vcpkg.json` manifest is retained for environments that already standardize
on vcpkg, but the normal CMake workflow does not use it.
