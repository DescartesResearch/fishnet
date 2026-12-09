#include <gtest/gtest.h>
#include <fishnet/SweepLine.hpp>
#include <fishnet/Vec2D.hpp>
#include <fishnet/PolygonFilter.hpp>
#include "ShapeSamples.h"
#include <fishnet/TestUtil.hpp>

using namespace fishnet::test;
using namespace fishnet::geometry;

struct xOrdering{
    bool operator()(const Vec2D<double> & lhs, const Vec2D<double> & rhs) const noexcept {
        return lhs.x < rhs.x;
    }
};

struct yOrdering {
    bool operator()(const Vec2D<double> & lhs, const Vec2D<double> & rhs) const noexcept {
        return lhs.y < rhs.y;
    }
};

using MySweepLine = SweepLine<Vec2D<double>,std::vector<std::string>, xOrdering>;

struct MyPointInsertEvent: public MySweepLine::InsertEvent{
public:
    MyPointInsertEvent(const Vec2D<double> & obj):MySweepLine::InsertEvent(obj){}
    
    virtual void process(MySweepLine & sweepLine, std::vector<std::string> & output) const {
        sweepLine.addSLS(this->obj);
        output.push_back("Inserting: "+obj->toString());
    }

    virtual double eventPoint() const noexcept {
        return this->getObject().y;
    }
};

struct MyPointRemoveEvent: public MySweepLine::RemoveEvent{
public:
    MyPointRemoveEvent(const Vec2D<double> & obj):MySweepLine::RemoveEvent(obj){}
    
    virtual void process(MySweepLine & sweepLine, std::vector<std::string> & output) const {
        sweepLine.removeSLS(this->obj);
        output.push_back("Removing: "+obj->toString());
    }

    virtual double eventPoint() const noexcept {
        return this->getObject().y;
    }
};


TEST(SweepLineTest, simple) {
    std::vector<Vec2D<double>>  points  =  {
        {1,1},{2,1},{2,5},{5,1},{-2,4}
    };
    auto eventMapper = [](const Vec2D<double> & vec){
        std::vector<MySweepLine::eventPointer> events;
        events.emplace_back(std::make_unique<MyPointInsertEvent>(vec));
        events.emplace_back(std::make_unique<MyPointRemoveEvent>(vec));
        return events;
    };
    std::vector<std::string> output;
    MySweepLine sweepLine;
    sweepLine.addEvents(points,eventMapper);

    auto result = sweepLine.sweep(output);
    EXPECT_SIZE(result,10);
}

TEST(SweepLineTest, polygonFiltering) {
    std::vector<SimplePolygon<double>> polygons =  {
        SimplePolygonSamples::aaBB({4,4},{0,0}),
        SimplePolygonSamples::aaBB({2,2},{3,3}),
        SimplePolygonSamples::aaBB({-1.1,-1.1},{-1.0,-1.0})
    };


    auto binaryFilterCondition = [](const SimplePolygon<double> & p, const SimplePolygon<double> & underTest){
        return not p.contains(underTest);
    };
    auto areaFilter = [](const SimplePolygon<double> & p){
        return p.area() >= 0.5;
    };
    auto filtered = filter(polygons,binaryFilterCondition,areaFilter);

    EXPECT_CONTAINS(filtered,polygons[0]);
    EXPECT_SIZE(filtered,1);

    auto filtered_view = filter(std::views::all(polygons) | std::views::transform([](const auto & v){return v;}),binaryFilterCondition,areaFilter);
    EXPECT_SIZE(filtered_view, 1); //added test for views, to discover reference errors

}
TEST(SweepLineTest, unaryOnlyPolygonFilteringMatchesSweep) {
    using P = SimplePolygon<double>;
    std::vector<P> polygons =  {
        SimplePolygonSamples::aaBB({4,4},{0,0}),
        SimplePolygonSamples::aaBB({2,2},{3,3}), // contained in the first polygon
        SimplePolygonSamples::aaBB({-1.1,-1.1},{-1.0,-1.0}), // fails the area filter
        SimplePolygonSamples::aaBB({5,5},{6,6})
    };
    auto areaFilter = [](const P & p){
        return p.area() >= 0.5;
    };
    auto acceptAll = [](const P &, const P &){
        return true;
    };
    auto expected = filter(polygons, acceptAll, areaFilter); // full sweep
    EXPECT_SIZE(expected, 3);
    EXPECT_UNSORTED_RANGE_EQ(filter(polygons, areaFilter), expected);
}

TEST(SweepLineTest, unaryOnlyProjectedFilteringMatchesSweep) {
    using P = SimplePolygon<double>;
    std::vector<std::pair<int,P>> elements = {
        {0, SimplePolygonSamples::aaBB({4,4},{0,0})},
        {1, SimplePolygonSamples::aaBB({2,2},{3,3})}, // contained in the first polygon
        {2, SimplePolygonSamples::aaBB({-1.1,-1.1},{-1.0,-1.0})}, // fails the area filter
        {3, SimplePolygonSamples::aaBB({5,5},{6,6})}
    };
    auto proj = [](const std::pair<int,P> & element){
        return element.second;
    };
    auto areaFilter = [](const P & p){
        return p.area() >= 0.5;
    };
    auto acceptAll = [](const P &, const P &){
        return true;
    };
    auto expected = filter(elements, proj, acceptAll, areaFilter); // full sweep
    EXPECT_SIZE(expected, 3);
    EXPECT_UNSORTED_RANGE_EQ(filter(elements, proj, areaFilter), expected);
}

TEST(SweepLineTest, polygonFilteringEqualHorizontalExtent) {
    std::vector<SimplePolygon<double>> polygons = {
        SimplePolygonSamples::aaBB({0,0},{2,2}),
        SimplePolygonSamples::aaBB({0,1},{2,3})
    };
    auto rejectOverlapping = [](const SimplePolygon<double> &, const SimplePolygon<double> &){
        return false;
    };
    auto filtered = filter(polygons,rejectOverlapping,fishnet::util::TruePredicate());
    EXPECT_SIZE(filtered,1);
    EXPECT_CONTAINS(filtered,polygons[1]);
}

TEST(SweepLineTest, aabbOrderingsKeepWrappersWithEqualExtent) {
    using Wrapper = BoundingBoxWrapper<SimplePolygon<double>>;
    std::vector<Wrapper> sameHorizontalExtent = {
        Wrapper(SimplePolygonSamples::aaBB({0,0},{2,2})),
        Wrapper(SimplePolygonSamples::aaBB({0,1},{2,3}))
    };
    SweepLine<Wrapper,std::vector<SimplePolygon<double>>,HorizontalAABBOrdering<Wrapper>> horizontal;
    for(const auto & wrapper: sameHorizontalExtent)
        horizontal.addSLS(&wrapper);
    EXPECT_SIZE(horizontal.getSLS(),2);

    std::vector<Wrapper> sameVerticalExtent = {
        Wrapper(SimplePolygonSamples::aaBB({0,0},{2,2})),
        Wrapper(SimplePolygonSamples::aaBB({1,0},{3,2}))
    };
    SweepLine<Wrapper,std::vector<SimplePolygon<double>>,VerticalAABBOrdering<Wrapper>> vertical;
    for(const auto & wrapper: sameVerticalExtent)
        vertical.addSLS(&wrapper);
    EXPECT_SIZE(vertical.getSLS(),2);
}

TEST(SweepLineTest, projectedBounds) {
    std::vector<Vec2D<double>> points = {{1,1},{2,5},{3,1},{5,2}};
    MySweepLine sweepLine;
    for(const auto & point: points)
        sweepLine.addSLS(&point);
    auto x = [](const Vec2D<double> & point){ return point.x; };
    EXPECT_EQ(*sweepLine.lowerBound(2.0,x),&points[1]);
    EXPECT_EQ(*sweepLine.lowerBound(2.5,x),&points[2]);
    EXPECT_EQ(*sweepLine.upperBound(2.0,x),&points[2]);
    EXPECT_EQ(sweepLine.lowerBound(6.0,x),sweepLine.getSLS().end());
    EXPECT_EQ(sweepLine.upperBound(0.0,x),sweepLine.getSLS().begin());
}

static auto overlappingWrappers(const auto & sweepLine, const auto & query, const auto * wrapper) {
    auto [lower, upper] = query.window(*wrapper);
    auto candidates = std::ranges::subrange(sweepLine.lowerBound(lower, query.startOf), sweepLine.upperBound(upper, query.startOf));
    return fishnet::util::toVector(candidates | std::views::filter(query.overlaps(wrapper)));
}

TEST(SweepLineTest, horizontalOverlapQueryFindsOnlyOverlappingWrappers) {
    using Wrapper = BoundingBoxWrapper<SimplePolygon<double>>;
    using Ordering = HorizontalAABBOrdering<Wrapper>;
    std::vector<Wrapper> wrappers = {
        Wrapper(SimplePolygonSamples::aaBB({4,0},{6,2})), // self
        Wrapper(SimplePolygonSamples::aaBB({0,0},{5,2})), // wide, starts far left but overlaps
        Wrapper(SimplePolygonSamples::aaBB({1,0},{3,2})), // left, disjoint
        Wrapper(SimplePolygonSamples::aaBB({5,0},{8,2})), // right, overlapping
        Wrapper(SimplePolygonSamples::aaBB({6,0},{7,2})), // right, touching
        Wrapper(SimplePolygonSamples::aaBB({7,0},{9,2}))  // right, disjoint
    };
    SweepLine<Wrapper,std::vector<SimplePolygon<double>>,Ordering> sweepLine;
    for(const auto & wrapper: wrappers)
        sweepLine.addSLS(&wrapper);
    auto query = AABBOverlapQuery<Wrapper,Ordering>(wrappers);
    auto expected = std::vector<const Wrapper *>{&wrappers[1],&wrappers[3],&wrappers[4]};
    EXPECT_UNSORTED_RANGE_EQ(overlappingWrappers(sweepLine,query,&wrappers[0]),expected);
    sweepLine.removeSLS(&wrappers[0]);
    EXPECT_UNSORTED_RANGE_EQ(overlappingWrappers(sweepLine,query,&wrappers[0]),expected); // wrapper does not have to be in the status
}

TEST(SweepLineTest, verticalOverlapQueryFindsOnlyOverlappingWrappers) {
    using Wrapper = BoundingBoxWrapper<SimplePolygon<double>>;
    using Ordering = VerticalAABBOrdering<Wrapper>;
    std::vector<Wrapper> wrappers = {
        Wrapper(SimplePolygonSamples::aaBB({0,4},{2,6})), // self
        Wrapper(SimplePolygonSamples::aaBB({0,5},{2,10})), // tall, starts far above but overlaps
        Wrapper(SimplePolygonSamples::aaBB({0,7},{2,9})), // above, disjoint
        Wrapper(SimplePolygonSamples::aaBB({0,2},{2,5})), // below, overlapping
        Wrapper(SimplePolygonSamples::aaBB({0,3},{2,4})), // below, touching
        Wrapper(SimplePolygonSamples::aaBB({0,1},{2,3}))  // below, disjoint
    };
    SweepLine<Wrapper,std::vector<SimplePolygon<double>>,Ordering> sweepLine;
    for(const auto & wrapper: wrappers)
        sweepLine.addSLS(&wrapper);
    auto overlapping = overlappingWrappers(sweepLine,AABBOverlapQuery<Wrapper,Ordering>(wrappers),&wrappers[0]);
    EXPECT_UNSORTED_RANGE_EQ(overlapping,std::vector<const Wrapper *>{&wrappers[1],&wrappers[3],&wrappers[4]});
}

TEST(SweepLineTest, polygonFilteringSkipsHorizontallyDisjointPolygons) {
    std::vector<SimplePolygon<double>> polygons = {
        SimplePolygonSamples::aaBB({0,0},{2,2}),
        SimplePolygonSamples::aaBB({3,1},{5,3})
    };
    auto rejectAll = [](const SimplePolygon<double> &, const SimplePolygon<double> &){
        return false;
    };
    auto filtered = filter(polygons,rejectAll,fishnet::util::TruePredicate());
    EXPECT_UNSORTED_RANGE_EQ(filtered,polygons);
}
