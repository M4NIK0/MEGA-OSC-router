# MEGA OSC router

This project aims to give a fully supported OSC router including modules to include and manage internally OSC integrations (for VRChat or others) through plugins loaded and started at any point during runtime.

## Configure and build

Boost.Log and the header-only OSCCPP library are downloaded automatically by CPM. Qt 6.5 or newer must
be installed separately because Qt does not support being embedded as a normal
CPM subdirectory:

```sh
cmake -S . -B build
cmake --build build
```

The application uses Boost.Log's `BOOST_LOG_TRIVIAL` logger. The `boost-log`
CPM dependency supplies Boost.Log and its required Boost libraries. The first
configure/build downloads and compiles the dependencies, so it can take
significantly longer than subsequent builds.

The router loads `config.cfg` at startup; pass another config path as the
first command-line argument. The example config has separate `inputs`,
`outputs`, and `vrc` sections. Each input's `host` is the local IPv4 interface
to bind (`127.0.0.1` for local traffic only, `0.0.0.0` for all interfaces).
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

## Create a distributable package

The install tree includes Qt runtime libraries and plugins when the Qt
deployment API is available. CPack then creates archives containing the
executable and its required libraries:

```sh
cmake --install build --prefix build/install
cd build
cpack
```

The default generators produce `.tar.gz` and `.zip` packages. Select a
specific generator with `cpack -G TGZ` or `cpack -G ZIP`.

The `vcpkg.json` manifest is retained for environments that already standardize
on vcpkg, but the normal CMake workflow does not use it.
