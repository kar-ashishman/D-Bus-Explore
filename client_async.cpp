#include <sdbus-c++/sdbus-c++.h>
#include <chrono>
#include <future>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

namespace {
constexpr auto SERVICE_NAME   = "org.example.Thermostat";
constexpr auto OBJECT_PATH    = "/org/example/Thermostat";
constexpr auto INTERFACE_NAME = "org.example.Thermostat";
} // namespace

int main() {
    auto connection = sdbus::createSessionBusConnection();
    auto proxy = sdbus::createProxy(*connection, SERVICE_NAME, OBJECT_PATH);

    proxy->uponSignal("AlertTriggered")
        .onInterface(INTERFACE_NAME)
        .call([](const std::string& reason, double delta) {
            std::cout << "[SIGNAL] AlertTriggered: " << reason
                      << " (delta: " << delta << " C)\n";
        });
    proxy->finishRegistration();

    // Event loop thread dispatches both incoming signals and async method replies
    std::thread eventThread([&connection]() {
        connection->enterEventLoop();
    });

    try {
        // 1. Async call that succeeds and triggers AlertTriggered (29.0 > 22.5 + 5.0)
        auto firstDone = std::make_shared<std::promise<void>>();
        auto firstFuture = firstDone->get_future();

        proxy->callMethodAsync("SetTarget")
            .onInterface(INTERFACE_NAME)
            .withArguments(29.0)
            .uponReplyInvoke([firstDone](std::optional<sdbus::Error> error, const std::string& status) {
                if (error) {
                    std::cerr << "[Async Error] " << error->getName() << ": " << error->getMessage() << "\n";
                } else {
                    std::cout << "[Async Reply] SetTarget(29.0) -> " << status << "\n";
                }
                firstDone->set_value();
            });

        // 2. Async call with an out-of-range temperature (50.0 C)
        auto secondDone = std::make_shared<std::promise<void>>();
        auto secondFuture = secondDone->get_future();

        proxy->callMethodAsync("SetTarget")
            .onInterface(INTERFACE_NAME)
            .withArguments(50.0)
            .uponReplyInvoke([secondDone](std::optional<sdbus::Error> error, const std::string& status) {
                if (error) {
                    std::cerr << "[Async Error] " << error->getName() << ": " << error->getMessage() << "\n";
                } else {
                    std::cout << "[Async Reply] SetTarget(50.0) -> " << status << "\n";
                }
                secondDone->set_value();
            });

        // Main thread stays free while the event loop thread processes replies and signals
        firstFuture.wait();
        secondFuture.wait();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } catch (const sdbus::Error& e) {
        std::cerr << "[D-Bus Setup Error] " << e.getName() << ": " << e.getMessage() << "\n";
    }

    connection->leaveEventLoop();
    if (eventThread.joinable()) {
        eventThread.join();
    }

    return 0;
}
