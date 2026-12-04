#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "system/AuthenticationManager.hpp"
#include "system/ReservationService.hpp"
#include "core/Reservation.hpp"
#include "core/Flight.hpp"
#include "core/Seat.hpp"
#include "core/Aircraft.hpp"
#include "payment/Cash.hpp"
#include "roles/Passenger.hpp"
#include "repositories/PassengerRepository.hpp"
#include "repositories/ReservationRepository.hpp"
#include "repositories/FlightRepository.hpp"
#include "utils/JsonHandler.hpp"
#include "utils/PathConfig.hpp"
#include <memory>

// RAII fixture to guarantee deterministic, isolated, and idempotent test execution
struct TestEnvFixture {
    json origPassengers;
    json origFlights;
    json origReservations;

    TestEnvFixture() {
        PathConfig::setDataDir(PathConfig::testDataDir());
        origPassengers   = JsonHandler::loadJson(PathConfig::getPassengersPath());
        origFlights      = JsonHandler::loadJson(PathConfig::getFlightsPath());
        origReservations = JsonHandler::loadJson(PathConfig::getReservationsPath());
    }

    ~TestEnvFixture() {
        JsonHandler::saveJson(PathConfig::getPassengersPath(), origPassengers);
        JsonHandler::saveJson(PathConfig::getFlightsPath(), origFlights);
        JsonHandler::saveJson(PathConfig::getReservationsPath(), origReservations);
        PathConfig::setDataDir("data");
    }
};

TEST_CASE("Full User Journey - Passenger", "[system][UAT][FRS-3.3][FRS-3.7][L2]") {
    TestEnvFixture fixture;

    std::string passengerPath   = PathConfig::getPassengersPath();
    std::string reservationPath = PathConfig::getReservationsPath();
    std::string flightPath      = PathConfig::getFlightsPath();
    std::string adminPath       = PathConfig::getAdministratorsPath();
    std::string agentPath       = PathConfig::getBookingAgentsPath();

    // 1. Authentication Manager setup
    AuthenticationManager auth(adminPath, agentPath, passengerPath);

    // 2. User Sign-up
    PassengerRepository pRepo(passengerPath);
    auto passenger = std::make_shared<Passenger>("UserTest", "pass123");
    bool added = pRepo.add(passenger->toJson());
    REQUIRE(added == true);

    // 3. Login
    auto user = auth.login(Roles::Passenger, "UserTest", "pass123");
    REQUIRE(user != nullptr);
    REQUIRE(user->getRole() == Roles::Passenger);

    // 4. Flight Search & Selection
    FlightRepository fRepo(flightPath);
    auto allFlights = fRepo.getAll();
    REQUIRE(!allFlights.empty());

    std::shared_ptr<Flight> flight = nullptr;
    for (const auto& fJson : allFlights) {
        auto tempFlight = std::make_shared<Flight>(Flight::fromJson(fJson));
        if (tempFlight->getStatus() == FlightStatus::Scheduled) {
            flight = tempFlight;
            break;
        }
    }
    REQUIRE(flight != nullptr);

    // 5. Seat Selection
    auto aircraft = flight->getAircraft();
    REQUIRE(aircraft != nullptr);
    aircraft->initializeSeats();
    auto seat = aircraft->getSeatById("1A");
    REQUIRE(seat != nullptr);
    REQUIRE(seat->isAvailableSeat() == true);

    // 6. Booking Process
    auto payment = std::make_shared<Cash>(seat->getSeatPrice());
    auto reservation = ReservationService::reserve(user, flight, seat, payment);

    REQUIRE(reservation != nullptr);
    REQUIRE(seat->isAvailableSeat() == false);

    // 7. Verify Persistence
    ReservationRepository rRepo(reservationPath);
    auto savedRes = rRepo.findById(reservation->getReservationId());
    REQUIRE(savedRes.has_value());
    REQUIRE(savedRes.value()["passengerId"] == user->getId());
    REQUIRE(savedRes.value()["flightNumber"] == flight->getFlightNumber());

    // 8. Check-In
    bool checkInSuccess = ReservationService::checkIn(user, reservation);
    REQUIRE(checkInSuccess == true);
    REQUIRE(reservation->isCheckedIn() == true);

    // Verify checked-in status persisted to JSON
    auto checkedInRes = rRepo.findById(reservation->getReservationId());
    REQUIRE(checkedInRes.has_value());
    REQUIRE(checkedInRes.value()["checkedIn"] == true);
}
