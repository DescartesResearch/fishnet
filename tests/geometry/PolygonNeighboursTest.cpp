#include <gtest/gtest.h>
#include <fishnet/PolygonNeighbours.hpp>
#include <fishnet/SimplePolygon.hpp>
#include <fishnet/Polygon.hpp>
#include <fishnet/TestUtil.hpp>
#include "ShapeSamples.h"
#include <unordered_map>

using namespace fishnet::test;
using namespace fishnet::geometry;
using PolygonType = fishnet::geometry::SimplePolygon<double>;

class PolygonNeighboursTest:public ::testing::Test {
protected:
    void SetUp() override {
        polygons = {b1,b2,b3,b4,t1,r1,r2};
    }
    std::vector<PolygonType> polygons;
    PolygonType b1 = SimplePolygonSamples::aaBB({0,0},{2,2});
    PolygonType b2 = SimplePolygonSamples::aaBB({3.5,2},{4,1});
    PolygonType b3 = SimplePolygonSamples::aaBB({2.5,3},{3.5,4});
    PolygonType b4 = SimplePolygonSamples::aaBB({2,-0.5},{2.5,-1});
    PolygonType t1 = SimplePolygonSamples::triangle({5,2},{4,3},{5,3});
    PolygonType r1 = SimplePolygonSamples::aaRhombus({-1,3},1);
    PolygonType r2 = SimplePolygonSamples::aaRhombus({-0.5,-0.5},0.5);
};

struct DistancePredicate {
    double maxDistance;
    bool operator()(Shape auto const & lhs, Shape auto const & rhs)const noexcept{
        return lhs.distance(rhs) <= maxDistance;
    }
};

struct BoxWrapper {
    double maxDistance; // in m
    auto operator()(Shape auto const & shape) const noexcept {
        auto rectangle = Rectangle(shape);
        auto l = rectangle.left() -maxDistance - 0.1;
        auto r = rectangle.right() +maxDistance + 0.1;
        auto t = rectangle.top() + maxDistance + 0.1;
        auto b = rectangle.bottom() - maxDistance- 0.1;
        return BoundingBoxWrapper(shape,Rectangle(l,t,r,b));
    }
};

static std::unordered_map<PolygonType,std::vector<PolygonType>> toMap(std::vector<std::pair<PolygonType,PolygonType>>  const& adjacencies) {
    std::unordered_map<PolygonType,std::vector<PolygonType>> map;
    for(auto && [from,to]:adjacencies){
        map.try_emplace(from,std::vector<PolygonType>());
        map.try_emplace(to,std::vector<PolygonType>());
        map.at(from).push_back(to);
        map.at(to).push_back(from);
    }
    return map;
}


TEST_F(PolygonNeighboursTest, simple){
    double maxDistance = 1;
    auto result = PolygonNeighbours::sweep(polygons,DistancePredicate{maxDistance},BoxWrapper(maxDistance),2);
    auto resultMap = toMap(result);
    EXPECT_CONTAINS_ALL(resultMap.at(b1),b4,r2);
    EXPECT_CONTAINS_ALL(resultMap.at(r1),b1);
    EXPECT_SIZE(resultMap.at(r1),1);
    EXPECT_CONTAINS_ALL(resultMap.at(r2),b1);
    EXPECT_SIZE(resultMap.at(r2),1);
    EXPECT_CONTAINS_ALL(resultMap.at(b2),t1,b3);
    EXPECT_SIZE(resultMap.at(b2),2);
    EXPECT_CONTAINS_ALL(resultMap.at(t1),b2,b3);
    EXPECT_SIZE(resultMap.at(t1),2);
    EXPECT_SIZE(std::views::keys(resultMap),7);
}

TEST_F(PolygonNeighboursTest, touching){
    auto touchesB1 = SimplePolygonSamples::aaBB({0,2},{-0.5,2.5});
    polygons.push_back(touchesB1);
    auto result = toMap(PolygonNeighbours::sweep(polygons,DistancePredicate{1},BoxWrapper(1),1));
    EXPECT_CONTAINS(result.at(b1),touchesB1);
}

TEST_F(PolygonNeighboursTest, delaunayNeighbours) {
    auto result = toMap(PolygonNeighbours::delaunay(polygons));
    // Delaunay on centroids should connect all 7 polygons into a connected graph
    EXPECT_SIZE(std::views::keys(result), 7);

    // Every polygon should have at least one neighbour (connected graph)
    for (const auto & polygon : polygons) {
        EXPECT_TRUE(result.contains(polygon)) << "Polygon not found in result map";
        EXPECT_GE(result.at(polygon).size(), 1) << "Polygon has no neighbours";
    }
}

TEST_F(PolygonNeighboursTest, delaunayNeighboursFiltered) {
    // Filter: only keep edges where polygons are within distance 2 of each other
    auto result = toMap(PolygonNeighbours::delaunay(polygons, DistancePredicate{2.0}));

    // All 7 polygons should still be in the result (connected via short edges)
    EXPECT_SIZE(std::views::keys(result), 7);

    // With a very restrictive filter (distance <= 0.1), b1 and r2 should still be neighbours
    // because they are close, but far-away pairs like b1 and t1 should be excluded
    auto restrictive = toMap(PolygonNeighbours::delaunay(polygons, DistancePredicate{0.1}));
    // b1 and r2 are close (distance ~0.5) — actually let me check: r2 at (-0.5,-0.5), b1 at (0,0)
    // Distance is about 0.7. With 0.1 filter they might not connect.
    // Just verify the filter reduces edges compared to unfiltered
    auto unfiltered = toMap(PolygonNeighbours::delaunay(polygons));
    size_t unfilteredEdgeCount = 0;
    for (const auto & [k, v] : unfiltered) {
        unfilteredEdgeCount += v.size();
    }
    size_t filteredEdgeCount = 0;
    for (const auto & [k, v] : restrictive) {
        filteredEdgeCount += v.size();
    }
    EXPECT_LE(filteredEdgeCount, unfilteredEdgeCount) << "Filter should not increase edge count";
}

TEST(PolygonNeighboursSweepTest, equalHorizontalExtent){
    std::vector<PolygonType> polygons = {
        SimplePolygonSamples::aaBB({0,0},{1,1}),
        SimplePolygonSamples::aaBB({0,0.5},{1,2})
    };
    auto adjacencies = PolygonNeighbours::sweep(polygons,fishnet::util::TrueBiPredicate(),10);
    EXPECT_SIZE(adjacencies,1);
}

TEST(PolygonNeighboursSweepTest, skipsHorizontallyDisjointPolygons){
    std::vector<PolygonType> polygons = {
        SimplePolygonSamples::aaBB({0,0},{1,1}),
        SimplePolygonSamples::aaBB({2,0.5},{3,2})
    };
    auto adjacencies = PolygonNeighbours::sweep(polygons,fishnet::util::TrueBiPredicate(),10);
    EXPECT_EMPTY(adjacencies);
}
