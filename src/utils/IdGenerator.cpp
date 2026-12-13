#include "utils/IdGenerator.hpp"

#include <cstdlib>
#include <stdexcept>

std::unordered_set<std::string> IdGenerator::usedIds;

namespace {

constexpr std::size_t kIdSpace = 1000; // 000-999

// One engine for the whole process. ARS_RANDOM_SEED makes every generated ID, IATA code and engineer name
// reproducible (scripts/run_tests.sh sets it, so a failing run can be replayed bit-for-bit); without it the
// engine is seeded from std::random_device as before.
std::mt19937& engine()
{
    static std::mt19937 rng = [] {
        if (const char* seed = std::getenv("ARS_RANDOM_SEED"); seed != nullptr && *seed != '\0')
        {
            return std::mt19937(static_cast<std::mt19937::result_type>(std::strtoul(seed, nullptr, 10)));
        }
        return std::mt19937(std::random_device{}());
    }();
    return rng;
}

} // namespace

// Helper function to generate random 3-digit strings
std::string IdGenerator::generateThreeDigit() {
    std::uniform_int_distribution<int> dist(0, static_cast<int>(kIdSpace) - 1);

    int num = dist(engine());
    std::ostringstream oss;
    oss << std::setw(3) << std::setfill('0') << num;
    return oss.str();
}

// Generates a unique 3-digit ID string (no duplicates per program run).
// Throws once all 1,000 IDs are taken instead of looping forever.
std::string IdGenerator::generateId() {
    if (usedIds.size() >= kIdSpace) {
        throw std::runtime_error("IdGenerator: all 1000 three-digit IDs are in use");
    }
    std::string id;
    do {
        id = generateThreeDigit();
    } while (usedIds.find(id) != usedIds.end());

    usedIds.insert(id);
    return id;
}

// Randomly selects one of the five airline IATA codes
std::string IdGenerator::getRandomIATACode() {
    static const std::vector<std::string> codes = { "EM", "AA", "MS", "EK", "QR" };
    std::uniform_int_distribution<size_t> dist(0, codes.size() - 1);
    return codes[dist(engine())];
}

// Returns a random engineer name for maintenance log assignment
std::string IdGenerator::getRandomEngineerName()
{
    static const std::vector<std::string> engNames = {
        "James Miller",
        "Olivia Brown",
        "Ethan Johnson",
        "Ava Davis",
        "Noah Wilson"
    };
    std::uniform_int_distribution<size_t> dist(0, engNames.size() - 1);
    return engNames[dist(engine())];
}
