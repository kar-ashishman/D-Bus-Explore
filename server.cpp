#include <sdbus-c++/sdbus-c++.h>
#include <iostream>
#include <string>

namespace {
constexpr auto SERVICE_NAME   = "org.example.Thermostat";
constexpr auto OBJECT_PATH    = "/org/example/Thermostat";
constexpr auto INTERFACE_NAME = "org.example.Thermostat";
} // namespace

int main() {
    auto connection = sdbus::createSessionBusConnection(SERVICE_NAME);
    auto object = sdbus::createObject(*connection, OBJECT_PATH);

    double currentTemp = 22.5;
    double targetTemp  = 24.0;

    object->registerMethod("SetTarget")
        .onInterface(INTERFACE_NAME)
        .withInputParamNames("new_target")
        .withOutputParamNames("status")
        .implementedAs([&object, &currentTemp, &targetTemp](double newTarget) -> std::string {
            if (newTarget < 10.0 || newTarget > 35.0) {
                throw sdbus::Error(
                    "org.example.Thermostat.Error.OutOfRange",
                    "Target temperature must be between 10.0 and 35.0 C"
                );
            }

            targetTemp = newTarget;

            if (targetTemp > currentTemp + 5.0) {
                object->emitSignal("AlertTriggered")
                    .onInterface(INTERFACE_NAME)
                    .withArguments("Large heating delta", targetTemp - currentTemp);
            }

            return "Target set to " + std::to_string(targetTemp) + " C";
        });

    object->registerProperty("TargetTemperature")
        .onInterface(INTERFACE_NAME)
        .withGetter([&targetTemp]() { return targetTemp; })
        .withSetter([&targetTemp](double val) {
            if (val < 10.0 || val > 35.0) {
                throw sdbus::Error(
                    "org.example.Thermostat.Error.InvalidValue",
                    "Temperature out of bounds"
                );
            }
            targetTemp = val;
        });

    object->registerProperty("CurrentTemperature")
        .onInterface(INTERFACE_NAME)
        .withGetter([&currentTemp]() { return currentTemp; });

    object->registerSignal("AlertTriggered")
        .onInterface(INTERFACE_NAME)
        .withParameters<std::string, double>("reason", "delta");

    object->finishRegistration();

    std::cout << "Thermostat server running on " << SERVICE_NAME << "...\n";
    connection->enterEventLoop();
    return 0;
}
