#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "repositories/FlightRepository.hpp"
#include "repositories/PassengerRepository.hpp"
#include "repositories/BookingAgentRepository.hpp"
#include "repositories/AdministratorRepository.hpp"
#include "repositories/ReservationRepository.hpp"
#include "repositories/MaintenanceRepository.hpp"
#include "utils/JsonHandler.hpp"
#include "utils/PathConfig.hpp"
#include "core/Flight.hpp"
#include "core/Aircraft.hpp"
#include <cstdio>

struct TempFileFixture {
    std::string path;
    TempFileFixture(const std::string& p, const json& initialData) : path(p) {
        JsonHandler::saveJson(path, initialData);
    }
    ~TempFileFixture() {
        std::remove(path.c_str());
    }
};

TEST_CASE("Repositories CRUD & Query Tests [FRS-1.4][FRS-2.1][FRS-2.2][FRS-2.3][L0]", "[repositories][L0]") {
    SECTION("FlightRepository CRUD and Search Query") {
        TempFileFixture fix(PathConfig::testDataDir() + "/test_repo_flights.json", json::array());
        FlightRepository repo(fix.path);

        auto craft = Aircraft::creat("Boeing 737", 50);
        Flight flight("FL-TEST-1", "Cairo", "Dubai", "2026-12-01 10:00", "2026-12-01 14:00", craft, FlightStatus::Scheduled, "G1");
        json flightJson = flight.toJson();

        // Add
        REQUIRE(repo.add(flightJson) == true);
        REQUIRE(repo.getAll().size() == 1);

        // Find by ID
        auto found = repo.findById("FL-TEST-1");
        REQUIRE(found.has_value());
        REQUIRE((*found)["origin"] == "Cairo");

        // Query findFlights
        auto matches = repo.findFlights("Cairo", "Dubai", "2026-12-01");
        REQUIRE(matches.size() == 1);
        REQUIRE(matches[0]->getFlightNumber() == "FL-TEST-1");

        auto noMatches = repo.findFlights("Cairo", "Paris", "2026-12-01");
        REQUIRE(noMatches.empty());

        // Update
        flightJson["gate"] = "G5";
        REQUIRE(repo.updateById("FL-TEST-1", flightJson) == true);
        auto updated = repo.findById("FL-TEST-1");
        REQUIRE((*updated)["gate"] == "G5");

        // Remove
        REQUIRE(repo.removeById("FL-TEST-1") == true);
        REQUIRE(repo.findById("FL-TEST-1") == std::nullopt);
    }

    SECTION("User Repositories Authentication & Lookup") {
        TempFileFixture fixPass(PathConfig::testDataDir() + "/test_repo_pass.json", json::array());
        PassengerRepository pRepo(fixPass.path);

        json passJson = {
            {"userId", "P900"},
            {"username", "alice_test"},
            {"passwordHash", "hashed123"},
            {"role", "Passenger"}
        };
        REQUIRE(pRepo.add(passJson) == true);

        auto foundByUname = pRepo.findByUsername("alice_test");
        REQUIRE(foundByUname.has_value());
        REQUIRE((*foundByUname)["userId"] == "P900");

        auto authSuccess = pRepo.authenticate("alice_test", "hashed123");
        REQUIRE(authSuccess.has_value());

        auto authFail = pRepo.authenticate("alice_test", "wrongHash");
        REQUIRE(authFail == std::nullopt);

        // Admin repository test
        TempFileFixture fixAdmin(PathConfig::testDataDir() + "/test_repo_admin.json", json::array());
        AdministratorRepository aRepo(fixAdmin.path);

        json adminJson = {
            {"userId", "A100"},
            {"username", "admin_root"},
            {"passwordHash", "root_hash"},
            {"role", "Administrator"}
        };
        REQUIRE(aRepo.add(adminJson) == true);
        REQUIRE(aRepo.findById("A100").has_value());
        REQUIRE(aRepo.removeById("A100") == true);
        REQUIRE(aRepo.findById("A100") == std::nullopt);
    }
}
