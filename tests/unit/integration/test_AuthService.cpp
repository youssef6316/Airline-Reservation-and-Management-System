#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "system/AuthenticationManager.hpp"
#include "utils/JsonHandler.hpp"
#include "utils/PathConfig.hpp"

struct AuthEnvFixture {
    json origAdmins;
    json origAgents;
    json origPassengers;

    AuthEnvFixture() {
        PathConfig::setDataDir(PathConfig::testDataDir());
        origAdmins = JsonHandler::loadJson(PathConfig::getAdministratorsPath());
        origAgents = JsonHandler::loadJson(PathConfig::getBookingAgentsPath());
        origPassengers = JsonHandler::loadJson(PathConfig::getPassengersPath());
    }

    ~AuthEnvFixture() {
        JsonHandler::saveJson(PathConfig::getAdministratorsPath(), origAdmins);
        JsonHandler::saveJson(PathConfig::getBookingAgentsPath(), origAgents);
        JsonHandler::saveJson(PathConfig::getPassengersPath(), origPassengers);
        PathConfig::setDataDir("data");
    }
};

TEST_CASE("AuthenticationManager Integration Tests [FRS-2.1][FRS-2.2][FRS-2.3][L1]", "[auth][L1]") {
    AuthEnvFixture fixture;

    AuthenticationManager auth(
        PathConfig::getAdministratorsPath(),
        PathConfig::getBookingAgentsPath(),
        PathConfig::getPassengersPath()
    );

    SECTION("Sign-In Restrictions & Success [FRS-2.1]") {
        // Admin sign-in is disallowed
        auto adminSignup = auth.signIn(Roles::Administrator, "new_admin", "pass123");
        REQUIRE(adminSignup == nullptr);

        // Passenger sign-in succeeds
        auto passenger = auth.signIn(Roles::Passenger, "fresh_passenger", "pass123");
        REQUIRE(passenger != nullptr);
        REQUIRE(passenger->getUserName() == "fresh_passenger");
        REQUIRE(passenger->getRole() == Roles::Passenger);
        REQUIRE(auth.getCurrentUser() == passenger);

        // Duplicate passenger username rejected
        auto dupPassenger = auth.signIn(Roles::Passenger, "fresh_passenger", "other_pass");
        REQUIRE(dupPassenger == nullptr);

        // Booking agent sign-in succeeds
        auto agent = auth.signIn(Roles::BookingAgent, "fresh_agent", "pass123");
        REQUIRE(agent != nullptr);
        REQUIRE(agent->getUserName() == "fresh_agent");
        REQUIRE(agent->getRole() == Roles::BookingAgent);

        // Duplicate agent username rejected
        auto dupAgent = auth.signIn(Roles::BookingAgent, "fresh_agent", "other_pass");
        REQUIRE(dupAgent == nullptr);
    }

    SECTION("Login & Session Lifecycle [FRS-2.2][FRS-2.3]") {
        // Ensure known user exists
        auth.signIn(Roles::Passenger, "login_user", "correct_pwd");
        auth.logout();
        REQUIRE(auth.getCurrentUser() == nullptr);

        // Valid login
        auto user = auth.login(Roles::Passenger, "login_user", "correct_pwd");
        REQUIRE(user != nullptr);
        REQUIRE(user->getUserName() == "login_user");
        REQUIRE(auth.getCurrentUser() == user);

        // Invalid password
        auth.logout();
        auto badPass = auth.login(Roles::Passenger, "login_user", "wrong_pwd");
        REQUIRE(badPass == nullptr);
        REQUIRE(auth.getCurrentUser() == nullptr);

        // Non-existent user
        auto noUser = auth.login(Roles::Passenger, "ghost_user", "pwd");
        REQUIRE(noUser == nullptr);
    }
}
