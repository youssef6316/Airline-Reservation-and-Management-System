#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "utils/JsonHandler.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// Scratch file outside the repository: ARS_TEST_TMP_DIR (set by scripts/run_tests.sh) or the system temp dir.
static std::string scratchJsonPath() {
    const char* tmp = std::getenv("ARS_TEST_TMP_DIR");
    fs::path dir = (tmp != nullptr && *tmp != '\0') ? fs::path(tmp) : fs::temp_directory_path() / "ars_json_handler";
    fs::create_directories(dir);
    return (dir / "test.json").string();
}

TEST_CASE("JsonHandler Persistence Logic", "[utils][JsonHandler][NFR-01][L0]") {
    std::string testFile = scratchJsonPath();
    
    // Cleanup before each test
    if (fs::exists(testFile)) fs::remove(testFile);

    SECTION("Save and Load JSON") {
        json data = { {"name", "Test"}, {"value", 123} };
        JsonHandler::saveJson(testFile, data);
        
        json loaded = JsonHandler::loadJson(testFile);
        REQUIRE(loaded["name"] == "Test");
        REQUIRE(loaded["value"] == 123);
    }

    SECTION("Read and Write Array") {
        json obj1 = { {"id", "1"}, {"name", "A"} };
        json obj2 = { {"id", "2"}, {"name", "B"} };
        
        JsonHandler::appendToFile(testFile, obj1);
        JsonHandler::appendToFile(testFile, obj2);
        
        json array = JsonHandler::readArray(testFile);
        REQUIRE(array.is_array());
        REQUIRE(array.size() == 2);
        REQUIRE(array[0]["id"] == "1");
        REQUIRE(array[1]["id"] == "2");
    }

    SECTION("Update and Remove by ID") {
        json obj1 = { {"id", "1"}, {"name", "OldName"} };
        JsonHandler::appendToFile(testFile, obj1);
        
        json updated = { {"id", "1"}, {"name", "NewName"} };
        bool updateRes = JsonHandler::updateById(testFile, "id", "1", updated);
        REQUIRE(updateRes == true);
        
        json data = JsonHandler::loadJson(testFile);
        REQUIRE(data[0]["name"] == "NewName");
        
        bool removeRes = JsonHandler::removeById(testFile, "id", "1");
        REQUIRE(removeRes == true);
        
        json finalData = JsonHandler::loadJson(testFile);
        REQUIRE(finalData.size() == 0);
    }

    SECTION("Handling Corrupt JSON") {
        // Create a corrupted JSON file (missing closing brace)
        std::ofstream ofs(testFile);
        ofs << "{\"name\": \"incomplete\""; 
        ofs.close();
        
        // Should return an empty array according to implementation
        json data = JsonHandler::loadJson(testFile);
        REQUIRE(data.is_array());
        REQUIRE(data.empty());
    }
}
