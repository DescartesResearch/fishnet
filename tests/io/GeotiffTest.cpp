#include <gtest/gtest.h>
#include <fishnet/TestUtil.hpp>
#include <fishnet/GeoTiff.hpp>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <fishnet/TemporaryDirectiory.h>

namespace fs = std::filesystem;
using namespace fishnet;
using namespace fishnet::test;

class GeoTiffTest : public ::testing::Test {
protected:
    util::AutomaticTemporaryDirectory tmpDir;
    fs::path tempFile;

    void SetUp() override {
        tempFile = tmpDir.get() / "test.tif";
        std::ofstream(tempFile).close(); // Create an empty GeoTiff file
    }
};

TEST_F(GeoTiffTest, init) {
    fs::path invalidFile = tmpDir.get() / "invalid.txt";
    std::ofstream(invalidFile).close(); // Create an invalid file
    EXPECT_THROW(GeoTiff {invalidFile}, std::invalid_argument);
    fs::remove(invalidFile);
}

TEST_F(GeoTiffTest, remove) {
    fishnet::GeoTiff geotiff(tempFile);
    EXPECT_EXISTS(tempFile);
    EXPECT_TRUE(geotiff.remove());
    EXPECT_NOT_EXISTS(tempFile);
}

TEST_F(GeoTiffTest, move) {
    fishnet::GeoTiff geotiff(tempFile);
    fs::path newPath = tmpDir.get() / "moved_test.tiff";
    geotiff.move(newPath);
    EXPECT_NOT_EXISTS(tempFile);
    EXPECT_EXISTS(newPath);
    // Test invalid path
    fs::path invalidPath = tmpDir.get() / "invalid_move.txt";
    EXPECT_THROW(geotiff.move(invalidPath), std::invalid_argument);
    EXPECT_EXISTS(newPath); // Original file should still exist
    EXPECT_NOT_EXISTS(invalidPath); // Invalid path should not exist
    // Cleanup
    fs::remove(newPath);
}

TEST_F(GeoTiffTest, copy) {
    fishnet::GeoTiff geotiff(tempFile);
    fs::path copyPath = tmpDir.get() / "copy_test.tif";
    fishnet::GeoTiff copiedGeoTiff = geotiff.copy(copyPath);
    EXPECT_EXISTS(tempFile);
    EXPECT_EXISTS(copyPath);
    fs::remove(copyPath);

    // Test invalid path
    fs::path invalidPath = tmpDir.get() / "invalid_copy.txt";
    EXPECT_THROW(geotiff.copy(invalidPath), std::invalid_argument);
    EXPECT_EXISTS(tempFile); // Original file should still exist
    EXPECT_NOT_EXISTS(invalidPath); // Invalid path should not exist
}

TEST_F(GeoTiffTest, toString) {
    fishnet::GeoTiff geotiff(tempFile);
    EXPECT_EQ(geotiff.toString(), "Geotiff: " + tempFile.string());
}
TEST_F(GeoTiffTest, exists) {
    fishnet::GeoTiff geotiff(tempFile);
    EXPECT_EXISTS(tempFile);
    EXPECT_TRUE(geotiff.exists());

    // Remove the file and check again
    fs::remove(tempFile);
    EXPECT_NOT_EXISTS(tempFile);
    EXPECT_FALSE(geotiff.exists());
}

