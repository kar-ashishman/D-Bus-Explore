#include <sdbus-c++/sdbus-c++.h>
#include <chrono>
#include <iostream>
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

    // Subscribe to the AlertTriggered signal
    proxy->uponSignal("AlertTriggered")
        .onInterface(INTERFACE_NAME)
        .call([](const std::string& reason, double delta) {
            std::cout << "[SIGNAL] AlertTriggered: " << reason
                      << " (delta: " << delta << " C)\n";
        });
    proxy->finishRegistration();

    // Run the D-Bus event loop on a background thread so signals are received asynchronously
    std::thread eventThread([&connection]() {
        connection->enterEventLoop();
    });

    try {
        // Read read-only and read-write properties
        double currentTemp = proxy->getProperty("CurrentTemperature")
                                 .onInterface(INTERFACE_NAME);
        double targetTemp = proxy->getProperty("TargetTemperature")
                                .onInterface(INTERFACE_NAME);

        std::cout << "Current temperature: " << currentTemp << " C\n";
        std::cout << "Initial target temperature: " << targetTemp << " C\n";

        // Set a new target temperature via property setter
        proxy->setProperty("TargetTemperature")
            .onInterface(INTERFACE_NAME)
            .toValue(23.5);
        std::cout << "Updated TargetTemperature property to 23.5 C\n";

        // Call SetTarget with a large delta (currentTemp is 22.5, so 29.0 triggers AlertTriggered)
        std::string status;
        proxy->callMethod("SetTarget")
            .onInterface(INTERFACE_NAME)
            .withArguments(29.0)
            .storeResultsTo(status);
        std::cout << "SetTarget response: " << status << "\n";

        // Give the event loop a brief moment to print any incoming signal
        std::this_thread::sleep_for(std::chrono::milliseconds(200));

        // Demonstrate error handling with an out-of-range value
        std::cout << "Attempting out-of-range target (50.0 C)...\n";
        proxy->callMethod("SetTarget")
            .onInterface(INTERFACE_NAME)
            .withArguments(50.0)
            .storeResultsTo(status);
    } catch (const sdbus::Error& e) {
        std::cerr << "[D-Bus Error] " << e.getName() << ": " << e.getMessage() << "\n";
    }

    connection->leaveEventLoop();
    if (eventThread.joinable()) {
        eventThread.join();
    }

    return 0;
}
