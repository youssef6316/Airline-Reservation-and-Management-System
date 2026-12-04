#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "utils/IdGenerator.hpp"
#include <unordered_set>
#include <string>
#include <algorithm>
#include <cctype>
#include <stdexcept>

TEST_CASE("IdGenerator::generateId uniqueness and format", "[utils][IdGenerator][FRS-1.6][FRS-3.3][L0]")
{
    SECTION("Generate 1000 unique 3-digit numeric IDs")
    {
        std::unordered_set<std::string> generated;
        const int count = 1000;

        for (int i = 0; i < count; ++i)
        {
            generated.insert(IdGenerator::generateId());
        }

        // 1. Proves 100% uniqueness across all 1,000 possible IDs
        REQUIRE(generated.size() == count);

        // 2. Proves every generated ID has length 3 and contains only digits
        bool allValidFormat = std::all_of(generated.begin(), generated.end(), [](const std::string &id)
                                          { return id.length() == 3 && std::all_of(id.begin(), id.end(), [](unsigned char c)
                                                                                   { return std::isdigit(c); }); });
        REQUIRE(allValidFormat);
    }
}

TEST_CASE("IdGenerator::generateId fails fast when the 3-digit space is exhausted", "[utils][IdGenerator][L0]")
{
    // Drain whatever is left of the 1,000-ID space in this process, then one more call must throw, not hang.
    for (int i = 0; i < 1000; ++i)
    {
        try { IdGenerator::generateId(); } catch (const std::runtime_error&) { break; }
    }
    REQUIRE_THROWS_AS(IdGenerator::generateId(), std::runtime_error);
}

TEST_CASE("IdGenerator::getRandomIATACode validity", "[utils][IdGenerator][FRS-1.6][FRS-3.3][L0]")
{
    SECTION("Generated codes are valid and cover the approved list")
    {
        const std::unordered_set<std::string> approved = {"EM", "AA", "MS", "EK", "QR"};
        std::unordered_set<std::string> observed;

        // 50 draws gives >99.99% probability of hitting all 5 codes
        for (int i = 0; i < 50; ++i)
        {
            observed.insert(IdGenerator::getRandomIATACode());
        }

        // 3. Proves no unapproved or out-of-bounds strings were returned
        bool allApproved = std::all_of(observed.begin(), observed.end(), [&](const std::string &code)
                                       { return approved.find(code) != approved.end(); });
        REQUIRE(allApproved);

        // 4. Proves the RNG distribution isn't stuck on a single index
        REQUIRE(observed.size() == approved.size());
    }
}

TEST_CASE("IdGenerator::getRandomEngineerName validity", "[utils][IdGenerator][FRS-1.6][FRS-3.3][L0]")
{
    SECTION("Generated names are valid and cover the approved list")
    {
        const std::unordered_set<std::string> approved = {
            "James Miller", "Olivia Brown", "Ethan Johnson", "Ava Davis", "Noah Wilson"};
        std::unordered_set<std::string> observed;

        for (int i = 0; i < 50; ++i)
        {
            observed.insert(IdGenerator::getRandomEngineerName());
        }

        // 5 & 6. Same validity and distribution coverage checks
        bool allApproved = std::all_of(observed.begin(), observed.end(), [&](const std::string &name)
                                       { return approved.find(name) != approved.end(); });
        REQUIRE(allApproved);
        REQUIRE(observed.size() == approved.size());
    }
}
