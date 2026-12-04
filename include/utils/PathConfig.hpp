#ifndef PATH_CONFIG_HPP
#define PATH_CONFIG_HPP

#include <cstdlib>
#include <string>

// Single source of truth for every persisted file. Production code and tests must build paths through
// this class, never with "data/..." literals, so a run can be redirected to an isolated directory.
class PathConfig {
private:
    static inline std::string dataDir = "data";

public:
    static void setDataDir(const std::string& dir) { dataDir = dir; }
    static const std::string& getDataDir() { return dataDir; }

    // Directory the test fixtures run against. scripts/run_tests.sh points ARS_TEST_DATA_DIR at a fresh
    // per-suite copy of data/test_env, so tracked fixtures are never modified, even if a test crashes.
    static std::string testDataDir() {
        const char* dir = std::getenv("ARS_TEST_DATA_DIR");
        return (dir != nullptr && *dir != '\0') ? std::string(dir) : std::string("data/test_env");
    }

    static std::string getPath(const std::string& filename) {
        if (dataDir.empty()) {
            return filename;
        }
        if (dataDir.back() == '/') {
            return dataDir + filename;
        }
        return dataDir + "/" + filename;
    }

    static std::string getFlightsPath()         { return getPath("flights.json"); }
    static std::string getReservationsPath()    { return getPath("reservations.json"); }
    static std::string getPassengersPath()      { return getPath("passengers.json"); }
    static std::string getBookingAgentsPath()   { return getPath("bookingAgents.json"); }
    static std::string getAdministratorsPath()  { return getPath("administrators.json"); }
    static std::string getAircraftsPath()       { return getPath("aircrafts.json"); }
    static std::string getMaintenanceLogsPath() { return getPath("maintenanceLogs.json"); }
    static std::string getReportsDir()          { return getPath("reports"); }
};

#endif // PATH_CONFIG_HPP
