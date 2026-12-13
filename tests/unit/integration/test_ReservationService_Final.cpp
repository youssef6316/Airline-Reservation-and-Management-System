#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "system/ReservationService.hpp"
#include "core/Seat.hpp"
#include "core/Flight.hpp"
#include "core/Reservation.hpp"
#include "core/Aircraft.hpp"
#include "payment/Cash.hpp"
#include "roles/Passenger.hpp"
#include "roles/BookingAgent.hpp"
#include "repositories/FlightRepository.hpp"
#include "utils/JsonHandler.hpp"
#include "utils/PathConfig.hpp"
#include <memory>

// RAII fixture to preserve test environment
struct IntegrationEnvFixture {
    json origFlights;
    json origReservations;

    IntegrationEnvFixture() {
        PathConfig::setDataDir(PathConfig::testDataDir());
        origFlights      = JsonHandler::loadJson(PathConfig::getFlightsPath());
        origReservations = JsonHandler::loadJson(PathConfig::getReservationsPath());
    }

    ~IntegrationEnvFixture() {
        JsonHandler::saveJson(PathConfig::getFlightsPath(), origFlights);
        JsonHandler::saveJson(PathConfig::getReservationsPath(), origReservations);
        PathConfig::setDataDir("data");
    }
};

TEST_CASE("ReservationService Integration Logic", "[integration][ReservationService][FRS-3.3][FRS-3.5][FRS-3.6][FRS-3.7][L1]") {
    IntegrationEnvFixture fixture;

    auto aircraft = Aircraft::creat("Boeing 747", 200);
    aircraft->initializeSeats();
    
    auto flight = std::make_shared<Flight>(
        "FL123", "NYC", "LON", "2026-11-01 10:00", "2026-11-01 22:00", 
        aircraft, FlightStatus::Scheduled, "A1"
    );
    
    // Ensure flight is persisted in repository so modifyReservation can query it
    FlightRepository fRepo(PathConfig::getFlightsPath());
    fRepo.add(flight->toJson());
    
    auto seat1A = aircraft->getSeatById("1A");
    auto seat1B = aircraft->getSeatById("1B");
    auto seatEconomy = aircraft->getSeatById("15A");
    REQUIRE(seat1A != nullptr);
    REQUIRE(seat1B != nullptr);
    REQUIRE(seatEconomy != nullptr);
    
    auto passenger = std::make_shared<Passenger>("JohnDoe", "pass123");
    auto payment = std::make_shared<Cash>(100.0);

    SECTION("Successful Reservation [FRS-3.3]") {
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        
        REQUIRE(reservation != nullptr);
        REQUIRE(reservation->getPassengerId() == passenger->getId());
        REQUIRE(seat1A->isAvailableSeat() == false);
    }

    SECTION("Failed Reservation - Seat Unavailable [FRS-3.3]") {
        seat1A->setAvailability(false);
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        
        REQUIRE(reservation == nullptr);
    }

    SECTION("Reservation Cancellation by Owner [FRS-3.6]") {
        seat1A->setAvailability(true);
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        REQUIRE(reservation != nullptr);
        
        bool cancelled = ReservationService::cancelReservation(passenger, reservation);
        REQUIRE(cancelled == true);
        REQUIRE(seat1A->isAvailableSeat() == true);
    }

    SECTION("Unauthorized Cancellation Attempt [FRS-1.3][FRS-3.6]") {
        seat1A->setAvailability(true);
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        
        auto attacker = std::make_shared<Passenger>("Attacker", "pass123");
        
        bool cancelled = ReservationService::cancelReservation(attacker, reservation);
        REQUIRE(cancelled == false);
        REQUIRE(seat1A->isAvailableSeat() == false);
    }

    SECTION("Reservation Cancellation by Authorized Booking Agent [FRS-3.6]") {
        seat1A->setAvailability(true);
        auto agent = std::make_shared<BookingAgent>("AgentSmith", "agent123");
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment, agent);
        REQUIRE(reservation != nullptr);

        bool cancelled = ReservationService::cancelReservation(agent, reservation);
        REQUIRE(cancelled == true);
        REQUIRE(seat1A->isAvailableSeat() == true);
    }

    SECTION("Digital Check-In Lifecycle & Invariants [FRS-3.7]") {
        seat1A->setAvailability(true);
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        REQUIRE(reservation != nullptr);
        REQUIRE(reservation->isCheckedIn() == false);

        // Unauthorized actor (booking agent) cannot check in
        auto agent = std::make_shared<BookingAgent>("AgentSmith", "agent123");
        bool agentCheckIn = ReservationService::checkIn(agent, reservation);
        REQUIRE(agentCheckIn == false);
        REQUIRE(reservation->isCheckedIn() == false);

        // Owning passenger successfully checks in
        bool passCheckIn = ReservationService::checkIn(passenger, reservation);
        REQUIRE(passCheckIn == true);
        REQUIRE(reservation->isCheckedIn() == true);

        // Duplicate check-in is rejected
        bool dupCheckIn = ReservationService::checkIn(passenger, reservation);
        REQUIRE(dupCheckIn == false);

        // Cancellation after check-in is strictly blocked [FRS-3.6 Invariant]
        bool cancelBlocked = ReservationService::cancelReservation(passenger, reservation);
        REQUIRE(cancelBlocked == false);
        REQUIRE(reservation->isCancelled() == false);
    }

    SECTION("Reservation Modification - Same Class Success & Cross-Class Rejection [FRS-3.5]") {
        seat1A->setAvailability(true);
        seat1B->setAvailability(true);
        auto reservation = ReservationService::reserve(passenger, flight, seat1A, payment);
        REQUIRE(reservation != nullptr);

        // 1. Cross-Class change (First to Economy) must be rejected
        bool crossClassRes = ReservationService::modifyReservation(passenger, reservation, seatEconomy);
        REQUIRE(crossClassRes == false);
        REQUIRE(reservation->getSeat()->getSeatID() == "1A");

        // 2. Same-Class change (First 1A to First 1B) must succeed
        bool sameClassRes = ReservationService::modifyReservation(passenger, reservation, seat1B);
        REQUIRE(sameClassRes == true);
        REQUIRE(reservation->getSeat()->getSeatID() == "1B");
        REQUIRE(reservation->getSeat()->isAvailableSeat() == false);

        // Verify persisted flight state
        auto updatedFlightJson = fRepo.findById("FL123");
        REQUIRE(updatedFlightJson.has_value());
        Flight updatedFlight = Flight::fromJson(*updatedFlightJson);
        REQUIRE(updatedFlight.getAircraft()->getSeatById("1A")->isAvailableSeat() == true);
        REQUIRE(updatedFlight.getAircraft()->getSeatById("1B")->isAvailableSeat() == false);
    }
}
