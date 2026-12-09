#pragma once
#include "SweepLine.hpp"
#include "BoundingBoxWrapper.hpp"
namespace fishnet::geometry {

namespace __impl{


// template<Shape S>
// using ShapeFilter = SweepLine<BoundingBoxWrapper<S>,std::vector<S>,HorizontalAABBOrdering<BoundingBoxWrapper<S>>>;

/**
 * @brief Type for Geometry Filter Sweepline
 * It stores the shapes as BoundingBoxWrapper objects in the SLS and sorts them from left to right
 * The output is a vector of the element type of the bounding box wrapper, which are passing the filter.
 * @tparam BoundingBoxWrapper type
 */
template<IBoundingBoxWrapper BBWrapper>
using GeometryFilter = SweepLine<BBWrapper, std::vector<typename BBWrapper::element_type>,HorizontalAABBOrdering<BBWrapper>>;


/**
 * @brief Insert event for Geometry Filter Sweepline
 * 
 * @tparam P polygon type
 * @tparam BinaryFilter (P,P) -> bool
 * @tparam Filter: (P) -> bool
 */
template<IBoundingBoxWrapper BBWrapper,util::BiPredicate<typename BBWrapper::geometry_type> BinaryFilter, util::Predicate<typename BBWrapper::geometry_type> Filter>
class ShapeFilterInsertEvent:public GeometryFilter<BBWrapper>::InsertEvent{
private:
    Filter & filter; 
    BinaryFilter & binaryFilter;
    const AABBOverlapQuery<BBWrapper,HorizontalAABBOrdering<BBWrapper>> & overlapQuery;

public:
    ShapeFilterInsertEvent(const BBWrapper & box,BinaryFilter  & binaryCondition, Filter  & condition, const AABBOverlapQuery<BBWrapper,HorizontalAABBOrdering<BBWrapper>> & overlapQuery):GeometryFilter<BBWrapper>::InsertEvent(box),filter(condition),binaryFilter(binaryCondition),overlapQuery(overlapQuery){}
    
    /**
     * @brief processing of this event
     * The binary filter is only tested against the shapes in the SLS, whose bounding boxes overlap with the bounding box of the shape under test
     * 
     * @param sweepLine 
     * @param output 
     */
    virtual void process(GeometryFilter<BBWrapper> & sweepLine, std::vector<typename BBWrapper::element_type> & output)const{
        const auto & polygonUnderTest = this->obj->getPolygon();
        if(not filter(polygonUnderTest))
            return; // directly return if polygon does not pass filter
        sweepLine.addSLS(this->obj);
        auto [lower, upper] = overlapQuery.window(*this->obj);
        auto candidates = std::ranges::subrange(sweepLine.lowerBound(lower, overlapQuery.startOf), sweepLine.upperBound(upper, overlapQuery.startOf));
        bool passesBinaryFilter = std::ranges::all_of(candidates | std::views::filter(overlapQuery.overlaps(this->obj)),[this,&polygonUnderTest](const BBWrapper * other){
            return binaryFilter(other->getPolygon(),polygonUnderTest);
        });
        if(passesBinaryFilter)
            output.push_back(this->obj->getElement());
    }

    /**
     * @brief EventPoint of Insert is the top of the bounding box (Sweepline goes from top to bottom)
     * 
     * @return fishnet::math::DEFAULT_NUMERIC 
     */
    virtual fishnet::math::DEFAULT_NUMERIC eventPoint() const noexcept {
        return this->obj->getBoundingBox().top();
    }
};

template<IBoundingBoxWrapper BBWrapper>
struct ShapeFilterRemoveEvent: public GeometryFilter<BBWrapper>::DefaultRemoveEvent {
    ShapeFilterRemoveEvent(const BBWrapper & box):GeometryFilter<BBWrapper>::DefaultRemoveEvent(box){}
    /**
     * @brief EventPoint of Removal is the bottom of the bounding box (Sweepline goes from top to bottom)
     * 
     * @return fishnet::math::DEFAULT_NUMERIC 
     */
    virtual fishnet::math::DEFAULT_NUMERIC eventPoint() const noexcept {
        return this->obj->getBoundingBox().bottom();
    }
};
}

template<std::ranges::forward_range R, class Proj, geometry::Shape G = std::invoke_result_t<Proj,std::ranges::range_value_t<std::remove_cvref_t<R>>>>
static std::vector<std::ranges::range_value_t<R>> filter(const R & elements, const Proj & proj, util::BiPredicate<G,G> auto binaryCondition, util::Predicate<G> auto condition) {
    using T = std::ranges::range_value_t<R>;
    using SweepLine_t = __impl::GeometryFilter<BoundingBoxWrapper<T,Proj>>;
    using BinaryFilter = decltype(binaryCondition);
    using Filter = decltype(condition);
    SweepLine_t sweepLine;
    std::vector<T> out;
    std::vector<BoundingBoxWrapper<T,Proj>> boundingBoxWrappers;
    boundingBoxWrappers.reserve(util::size(elements));
    std::ranges::for_each(elements,[&boundingBoxWrappers](const auto & p){boundingBoxWrappers.emplace_back(p);});
    auto overlapQuery = AABBOverlapQuery<BoundingBoxWrapper<T,Proj>,HorizontalAABBOrdering<BoundingBoxWrapper<T,Proj>>>(boundingBoxWrappers);
    std::ranges::for_each(boundingBoxWrappers,[&sweepLine,&binaryCondition,&condition,&overlapQuery](const auto & bbPptr){
        sweepLine.addEvent(std::make_unique<__impl::ShapeFilterInsertEvent<BoundingBoxWrapper<T,Proj>,BinaryFilter,Filter>>(bbPptr,binaryCondition,condition,overlapQuery));
        sweepLine.addEvent(std::make_unique<__impl::ShapeFilterRemoveEvent<BoundingBoxWrapper<T,Proj>>>(bbPptr));
    });
    return sweepLine.sweep(out);
}  

/**
 * @brief Filters a range of polygons and returns a list of all polygons that pass the filter(s)
 * 
 * @tparam R range type
 * @tparam BinaryFilter BiPredicate type
 * @tparam Filter Predicate type
 * @param polygons range of polygons of type P
 * @param binaryCondition 
 * @param condition 
 * @return std::vector<P>
 */
template<PolygonRange R,util::BiPredicate<std::ranges::range_value_t<R>> BinaryFilter, util::Predicate<std::ranges::range_value_t<R>> Filter = util::TruePredicate>
static std::vector<std::ranges::range_value_t<R>> filter( const R & polygons, BinaryFilter binaryCondition, Filter condition = Filter()) noexcept {
    return filter(polygons, util::Identity{}, binaryCondition, condition);
}

/**
 * @brief Filter overload with a projection and only a unary filter.
 * Without a binary filter no pair of elements can be rejected, so no sweep is required
 *
 * @tparam R range type
 * @tparam Proj projection from the element type to a shape
 * @param elements range of elements
 * @param proj projection applied to each element before testing the condition
 * @param condition
 * @return std::vector<T> elements whose projected shape passes the condition
 */
template<std::ranges::forward_range R, class Proj, geometry::Shape G = std::invoke_result_t<Proj,std::ranges::range_value_t<std::remove_cvref_t<R>>>>
static std::vector<std::ranges::range_value_t<R>> filter(const R & elements, const Proj & proj, util::Predicate<G> auto condition) {
    return fishnet::util::toVector(elements | std::views::filter([&proj, &condition](const auto & element){
        return condition(std::invoke(proj, element));
    }));
}

/**
 * @brief Polygon Filter overload with only a unary filter.
 * Without a binary filter no pair of polygons can be rejected, so no sweep is required
 *
 * @tparam R range type
 * @tparam Filter Predicate type
 * @param polygons range of Polygons of type P
 * @param condition
 * @return std::vector<P>
 */
template<PolygonRange R, util::Predicate<std::ranges::range_value_t<R>> Filter>
static std::vector<std::ranges::range_value_t<R>> filter(const R & polygons, Filter condition) noexcept {
    return filter(polygons, util::Identity{}, condition);
}
}