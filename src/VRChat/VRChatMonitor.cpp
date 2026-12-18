/*
** NYANIKO PROJECT, 2026
** VRChatMonitor.cpp
** File description:
** MEGA-OSC-router
*/

#include "VRChatMonitor.hpp"

#include <string_view>
#include <utility>

VRChatMonitor::VRChatMonitor(Router &router) : _router(router)
{
    this->_binding = router.server().bindAll(
        "/avatar/",
        [this](std::uint16_t port, const OSCPP::Server::Packet &packet) {
            // Other applications send parameters too, through other inputs.
            if (port == this->_router.vrchatPort())
                this->receive(packet);
        });
}

VRChatMonitor::~VRChatMonitor()
{
    this->_router.server().unbind(this->_binding);
}

VRChatMonitor::Updates VRChatMonitor::takeUpdates()
{
    const std::lock_guard lock(this->_mutex);
    return std::exchange(this->_updates, {});
}

void VRChatMonitor::receive(const OSCPP::Server::Packet &packet)
{
    constexpr std::string_view ParameterPrefix = "/avatar/parameters/";

    const OSCPP::Server::Message message(packet);
    const std::string_view address(message.address());
    OSCPP::Server::ArgStream args(message.args());
    if (args.atEnd())
        return;

    if (address == "/avatar/change") {
        std::string avatarId = args.string();
        const std::lock_guard lock(this->_mutex);
        this->_updates.avatarId = std::move(avatarId);
        this->_updates.parameters.clear();
        return;
    }
    if (!address.starts_with(ParameterPrefix))
        return;

    ParameterValue value;
    switch (args.tag()) {
        case 'T':
            value = true;
            break;
        case 'F':
            value = false;
            break;
        case 'i':
            value = args.int32();
            break;
        case 'f':
            value = args.float32();
            break;
        default:
            return;
    }
    const std::lock_guard lock(this->_mutex);
    this->_updates.parameters.insert_or_assign(
        std::string(address.substr(ParameterPrefix.size())), value);
}
