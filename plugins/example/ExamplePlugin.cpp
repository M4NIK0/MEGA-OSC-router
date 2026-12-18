/*
** NYANIKO PROJECT, 2026
** ExamplePlugin.cpp
** File description:
** MEGA-OSC-router
*/

#include <IPlugin.hpp>

#include <string_view>

namespace
{
    void sendChatboxMessage(IPluginContext &context, const char *text)
    {
        constexpr char address[] = "/chatbox/input";
        constexpr std::size_t typeTagOffset = (sizeof(address) + 3) & ~3u;

        OSCPP::Client::StaticPacket<64> packet;
        packet.openMessage(address, 2).string(text).closeMessage();

        // OSC encodes true as a "T" type tag with no payload; OSCPP has no
        // boolean writer, so replace the unused tag terminator.
        auto *data = static_cast<char *>(packet.data());
        data[typeTagOffset + 2] = 'T';
        context.send(packet);
    }
}

// Sends a periodic chatbox message, answers chatbox input, and reacts to Boop.
class ExamplePlugin : public IPlugin
{
    public:
        void run(IPluginContext &context) override
        {
            PluginMessage received;
            auto nextMessage = std::chrono::steady_clock::now();

            while (!context.stopRequested()) {
                const auto now = std::chrono::steady_clock::now();
                if (now >= nextMessage) {
                    sendChatboxMessage(
                        context, "Hello from the example plugin!");
                    nextMessage = now + std::chrono::seconds(1);
                    continue;
                }

                const auto timeout =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        nextMessage - now) + std::chrono::milliseconds(1);
                if (!context.receive(received, timeout))
                    continue;
                const auto message = received.message();
                const std::string_view address = message.address();
                if (address == "/avatar/parameters/Boop") {
                    auto args = message.args();
                    if (!args.atEnd()) {
                        const char tag = args.tag();
                        if (tag == 'T' || tag == 'F') {
                            const bool booped = tag == 'T';
                            if (booped && !this->_boopActive)
                                sendChatboxMessage(context, "Boop!");
                            this->_boopActive = booped;
                        }
                    }
                    continue;
                }
                if (address != "/chatbox/input")
                    continue;

                const auto reply = "Pong " + std::to_string(++this->_count);
                sendChatboxMessage(context, reply.c_str());
            }
        }

    private:
        std::int32_t _count = 0;
        bool _boopActive = false;
};

MEGA_OSC_PLUGIN(ExamplePlugin)
