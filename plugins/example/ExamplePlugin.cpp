/*
** NYANIKO PROJECT, 2026
** ExamplePlugin.cpp
** File description:
** MEGA-OSC-router
*/

#include <IPlugin.hpp>

#include <string_view>

// Answers every /example/ping with /example/pong and a counter.
class ExamplePlugin : public IPlugin
{
    public:
        void run(IPluginContext &context) override
        {
            PluginMessage received;

            while (!context.stopRequested()) {
                if (!context.receive(received, std::chrono::seconds(1)))
                    continue;
                if (std::string_view(received.message().address()) !=
                    "/example/ping")
                    continue;

                OSCPP::Client::StaticPacket<64> reply;
                reply.openMessage("/example/pong", 1)
                    .int32(++this->_count)
                    .closeMessage();
                context.send(reply);
            }
        }

    private:
        std::int32_t _count = 0;
};

MEGA_OSC_PLUGIN(ExamplePlugin)
