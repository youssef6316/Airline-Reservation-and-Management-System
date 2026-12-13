#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "roles/Administrator.hpp"
#include "roles/Passenger.hpp"
#include "core/Flight.hpp"
#include "core/Aircraft.hpp"
#include "crew/Pilot.hpp"
#include "crew/FlightAttendent.hpp"
#include "utils/JsonHandler.hpp"
#include "utils/PathConfig.hpp"

struct AdminEnvFixture {
    json origFlights;
    json origAircrafts;
    json origLogs;
    json origPassengers;

    AdminEnvFixture() {
        PathConfig::setDataDir(PathConfig::testDataDir());
        origFlights    = JsonHandler::loadJson(PathConfig::getFlightsPath());
        origAircrafts  = JsonHandler::loadJson(PathConfig::getAircraftsPath());
        origLogs       = JsonHandler::loadJson(PathConfig::getMaintenanceLogsPath());
        origPassengers = JsonHandler::loadJson(PathConfig::getPassengersPath());
    }

    ~AdminEnvFixture() {
        JsonHandler::saveJson(PathConfig::getFlightsPath(), origFlights);
        JsonHandler::saveJson(PathConfig::getAircraftsPath(), origAircrafts);
        JsonHandler::saveJson(PathConfig::getMaintenanceLogsPath(), origLogs);
        JsonHandler::saveJson(PathConfig::getPassengersPath(), origPassengers);
        PathConfig::setDataDir("data");
    }
};

TEST_CASE("Administrator Operations & Reports [FRS-1.1..1.6][FRS-4.1..4.3][L1]", "[admin][L1]") {
    AdminEnvFixture fixture;
    Administrator admin("super_admin", "A001", "hashed_pwd");

    SECTION("Flight Management Lifecycle [FRS-1.4]") {
        auto craft = Aircraft::creat("Airbus A330", 50);
        Flight fl("FL-ADM-1", "Cairo", "Tokyo", "2026-11-25 09:00", "2026-11-25 21:00", craft, FlightStatus::Scheduled, "Gate-1");

        // Add
        REQUIRE(admin.addFlight(fl) == true);
        auto allFlights = admin.viewAllFlights();
        bool found = false;
        for (const auto& f : allFlights) {
            if (f.getFlightNumber() == "FL-ADM-1") found = true;
        }
        REQUIRE(found == true);

        // Update
        Flight flUpdated("FL-ADM-1", "Cairo", "Tokyo", "2026-11-25 09:00", "2026-11-25 21:00", craft, FlightStatus::Delayed, "Gate-5");
        REQUIRE(admin.updateFlight("FL-ADM-1", flUpdated) == true);

        // Remove
        REQUIRE(admin.removeFlight("FL-ADM-1") == true);
        auto remainingFlights = admin.viewAllFlights();
        bool stillFound = false;
        for (const auto& f : remainingFlights) {
            if (f.getFlightNumber() == "FL-ADM-1") stillFound = true;
        }
        REQUIRE(stillFound == false);
    }

    SECTION("Aircraft Management & Maintenance Logging [FRS-1.2][FRS-1.6]") {
        auto craft = Aircraft::creat("Boeing 787", 80);
        REQUIRE(admin.addAircraft(*craft) == true);

        auto crafts = admin.viewAllAircrafts();
        REQUIRE(!crafts.empty());

        REQUIRE(admin.logMaintenance("Boeing 787", "Routine 100-hour inspection") == true);
        auto logs = admin.viewAllMaintenanceLogs();
        REQUIRE(!logs.empty());
        bool logFound = false;
        for (const auto& l : logs) {
            if (l.getAircraftName() == "Boeing 787") logFound = true;
        }
        REQUIRE(logFound == true);
    }

    SECTION("Crew Assignment to Flight [FRS-1.5]") {
        auto craft = Aircraft::creat("Embraer 175", 40);
        auto fl = std::make_shared<Flight>("FL-CREW-1", "Rome", "Madrid", "2026-11-28 10:00", "2026-11-28 12:30", craft, FlightStatus::Scheduled, "T1");
        admin.addFlight(*fl);

        auto pilot = std::make_shared<Pilot>("Capt. Smith");
        auto attendant = std::make_shared<FlightAttendant>("Sarah Connor");

        REQUIRE(admin.assignCrewToFlight(fl, pilot, attendant) == true);
        REQUIRE(fl->getPilot() != nullptr);
        REQUIRE(fl->getPilot()->getName() == "Capt. Smith");
        REQUIRE(fl->getFlightAttendant() != nullptr);
        REQUIRE(fl->getFlightAttendant()->getName() == "Sarah Connor");
    }

    SECTION("User Management & Reports Execution [FRS-1.1][FRS-4.1][FRS-4.2][FRS-4.3]") {
        Passenger p("test_user_adm", "P-ADM-1", "pwd_hash");
        REQUIRE(admin.addUser(p) == true);

        auto passengers = admin.viewAllPassengers();
        bool userFound = false;
        for (const auto& u : passengers) {
            if (u->getId() == "P-ADM-1") userFound = true;
        }
        REQUIRE(userFound == true);

        REQUIRE(admin.removeUser("P-ADM-1", Roles::Passenger) == true);

        // Reports execution must not crash
        admin.generateOperationalReport("2026-11");
        admin.generateMaintenanceReport("2026-11");
        admin.generateUserActivityReport("2026-11");
    }
}
