#include <fstream>
#include <fishnet/PathHelper.h>
#include <fishnet/TestUtil.hpp>
#include <fishnet/GeoPackage.hpp>
#include <fishnet/VectorIO.hpp>
#include <fishnet/Shapefile.hpp>
#include <fishnet/TemporaryDirectiory.h>

using namespace fishnet;
using namespace fishnet::test;
namespace fs = std::filesystem;

class GeoPackageTest : public ::testing::Test {
protected:
    util::AutomaticTemporaryDirectory tmpDir;
    fs::path tempFile;
    fs::path sampleFile = fishnet::util::PathHelper::projectDirectory() / "data" / "samples" / "Corvara_IT.gpkg";
    void SetUp() override {
        tempFile = tmpDir.get() / "test.gpkg";
        std::ofstream(tempFile).close(); // Create an empty GeoPackage file
        if (not fs::exists(sampleFile)) {
            GTEST_SKIP() << "Sample GeoPackage file not found: " << sampleFile;
    }
    }
};

TEST_F(GeoPackageTest, init) {
    fs::path invalidFile = tmpDir.get() / "invalid.txt";
    std::ofstream(invalidFile).close(); // Create an invalid file
    EXPECT_THROW(GeoPackage {invalidFile}, std::invalid_argument);
    fs::remove(invalidFile);
    EXPECT_NO_THROW(GeoPackage {tempFile});
}

TEST_F(GeoPackageTest, remove) {
    fishnet::GeoPackage geopackage(tempFile);
    EXPECT_EXISTS(tempFile);
    EXPECT_TRUE(geopackage.remove());
    EXPECT_NOT_EXISTS(tempFile);
}

TEST_F(GeoPackageTest, move) {
    fishnet::GeoPackage geopackage(tempFile);
    fs::path newPath = tmpDir.get() / "moved_test.gpkg";
    geopackage.move(newPath);
    EXPECT_NOT_EXISTS(tempFile);
    EXPECT_EXISTS(newPath);
    // Test invalid path
    fs::path invalidPath = tmpDir.get() / "invalid_move.txt";
    EXPECT_THROW(geopackage.move(invalidPath), std::invalid_argument);
    EXPECT_EXISTS(newPath); // Original file should still exist
    EXPECT_NOT_EXISTS(invalidPath); // Invalid path should not exist
    // Cleanup
    fs::remove(newPath);
}

TEST_F(GeoPackageTest, copy) {
    fishnet::GeoPackage geopackage(tempFile);
    fs::path copyPath = tmpDir.get() / "copy_test.gpkg";
    fishnet::GeoPackage copiedGeoPackage = geopackage.copy(copyPath);
    EXPECT_EXISTS(tempFile); // Original file should still exist
    EXPECT_EXISTS(copyPath); // Copied file should exist
    EXPECT_EQ(copiedGeoPackage.getPath(), copyPath);
    // Test invalid path
    fs::path invalidPath = tmpDir.get() / "invalid_copy.txt";
    EXPECT_THROW(geopackage.copy(invalidPath), std::invalid_argument);
    EXPECT_NOT_EXISTS(invalidPath); // Invalid path should not exist
    // Cleanup
    fs::remove(copyPath);
}

TEST_F(GeoPackageTest, toString) {
    fishnet::GeoPackage geopackage(tempFile);
    std::string expectedString = "GeoPackage: " + tempFile.string();
    EXPECT_EQ(geopackage.toString(), expectedString);
}

TEST_F(GeoPackageTest, exists) {
    fishnet::GeoPackage geopackage(tempFile);
    EXPECT_EXISTS(tempFile);
    EXPECT_TRUE(geopackage.exists());
    // Remove the file and check again
    fs::remove(tempFile);
    EXPECT_NOT_EXISTS(tempFile);
    EXPECT_FALSE(geopackage.exists());
}

TEST_F(GeoPackageTest, readNonExistentFile) {
    fs::path nonExistent = tmpDir.get() / "nonexistent.gpkg";
    auto result = VectorIO::tryRead<fishnet::geometry::OGRPolygonAdapter>(GeoPackage(nonExistent));
    EXPECT_FALSE(result.has_value());
}

TEST_F(GeoPackageTest, readSampleFile) {
    auto result = VectorIO::tryRead<fishnet::geometry::OGRPolygonAdapter>(GeoPackage(sampleFile));
    EXPECT_TRUE(result.has_value());
    auto layer = result.value();
    EXPECT_SIZE(layer.getFeatures(), 830);
}

TEST_F(GeoPackageTest, writeAndReadBack) {
    fs::path outputFile = tmpDir.get() / "test_output.gpkg";
    // Read original
    auto original = VectorIO::read<fishnet::geometry::OGRPolygonAdapter>(GeoPackage(sampleFile));
    EXPECT_SIZE(original.getFeatures(), 830);
    
    // Write to new file
    auto written = VectorIO::write(original, GeoPackage(outputFile));
    EXPECT_EXISTS(outputFile);
    
    // Read back
    auto readBack = VectorIO::read<fishnet::geometry::OGRPolygonAdapter>(written);
    EXPECT_SIZE(readBack.getFeatures(), 830);
    
    // Cleanup
    fs::remove(outputFile);
}

TEST_F(GeoPackageTest, genericReadAbstractVectorFile) {
    GeoPackage gpkg(sampleFile);
    auto layer = VectorIO::read<fishnet::geometry::OGRPolygonAdapter>(static_cast<const AbstractVectorFile&>(gpkg));
    EXPECT_SIZE(layer.getFeatures(), 830);
}

TEST_F(GeoPackageTest, genericTryReadAbstractVectorFile) {
    GeoPackage gpkg(sampleFile);
    auto result = VectorIO::tryRead<fishnet::geometry::OGRPolygonAdapter>(static_cast<const AbstractVectorFile&>(gpkg));
    EXPECT_TRUE(result.has_value());
    EXPECT_SIZE(result.value().getFeatures(), 830);
}

TEST_F(GeoPackageTest, genericWriteAbstractVectorFile) {
    fs::path outputFile = tmpDir.get() / "test_generic_output.gpkg";
    
    auto original = VectorIO::read<fishnet::geometry::OGRPolygonAdapter>(GeoPackage(sampleFile));
    
    GeoPackage outputGpkg(outputFile);
    auto result = VectorIO::write(original, static_cast<const AbstractVectorFile&>(outputGpkg));
    EXPECT_EXISTS(outputFile);
    
    // Verify it was written correctly
    auto readBack = VectorIO::read<fishnet::geometry::OGRPolygonAdapter>(GeoPackage(outputFile));
    EXPECT_SIZE(readBack.getFeatures(), 830);
    
    // Cleanup
    fs::remove(outputFile);
}
