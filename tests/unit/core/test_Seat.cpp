#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "core/Seat.hpp"
#include <memory>

// Mock Aircraft since Seat needs a shared_ptr<Aircraft> for the constructor
// Since we only need the pointer for the constructor and don't call any methods,
// a dummy class suffices.
class Aircraft
{
};

TEST_CASE("Seat Basic Logic", "[core][Seat][FRS-1.3][FRS-3.2][L0]")
{
    auto mockAircraft = std::make_shared<Aircraft>();
    Seat seat(12, 'A', SeatClass::First, 500, mockAircraft);

    SECTION("Initialization")
    {
        REQUIRE(seat.getRow() == 12);
        REQUIRE(seat.getColumn() == 'A');
        REQUIRE(seat.getSeatClass() == SeatClass::First);
        REQUIRE(seat.getSeatPrice() == 500);
        REQUIRE(seat.isAvailableSeat() == true);
        REQUIRE(seat.getSeatID() == "12A");
    }

    SECTION("Availability Transition")
    {
        seat.setAvailability(false);
        REQUIRE(seat.isAvailableSeat() == false);
        seat.setAvailability(true);
        REQUIRE(seat.isAvailableSeat() == true);
    }

    SECTION("Seat ID Parsing")
    {
        auto [row, col] = Seat::parseSeatId("15B");
        REQUIRE(row == 15);
        REQUIRE(col == 'B');

        auto [row2, col2] = Seat::parseSeatId("invalid");
        REQUIRE(row2 == 0);
        // Expect 'I' because 'invalid' starts with 'i' and is converted to upper
        REQUIRE(col2 == 'I');
    }

    SECTION("Class Conversion")
    {
        REQUIRE(Seat::seatClassToString(SeatClass::First) == "First");
        REQUIRE(Seat::seatClassFromString("Economy") == SeatClass::Economy);
        REQUIRE(Seat::seatClassFromString("business") == SeatClass::Business); // Case insensitivity check

        REQUIRE_THROWS_AS(Seat::seatClassFromString("SuperFirst"), std::invalid_argument);
    }
}
