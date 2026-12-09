#pragma once
#include <algorithm>
#include <utility>
#include <fishnet/CollectionConcepts.hpp>
#include <fishnet/IGeometry.hpp>
#include <fishnet/Rectangle.hpp>
#include <fishnet/NumericConcepts.hpp>
#include <fishnet/FunctionalConcepts.hpp>
namespace fishnet::geometry {

/**
 * @brief Wrapper for Polygon objects, which stores a (custom) bounding box 
 * 
 * @tparam P polygon type
 */
template<typename T, class ShapeProjection=util::Identity> requires fishnet::geometry::Shape<std::invoke_result_t<ShapeProjection,T>>
class BoundingBoxWrapper {
private:
    const T element; 
    Rectangle<fishnet::math::DEFAULT_NUMERIC> boundingBox;
    static inline ShapeProjection shapeProjection{};
public:
    using element_type = T;
    using geometry_type = std::invoke_result_t<ShapeProjection,T>;
    /**
     * @brief Construct a new Bounding Box Polygon object, with default axis-aligned bounding box
     * 
     * @param element 
     */
    BoundingBoxWrapper(const T & element):element(element),boundingBox(shapeProjection(element)){}

    /**
     * @brief Construct a new Bounding Box Polygon object, with custom bounding box rectangle
     * 
     * @param polygon 
     * @param boundingBox 
     */
    BoundingBoxWrapper(const T & element, const Rectangle<fishnet::math::DEFAULT_NUMERIC> & boundingBox):element(element),boundingBox(boundingBox){}

    const Rectangle<fishnet::math::DEFAULT_NUMERIC> & getBoundingBox() const noexcept {
        return this->boundingBox;
    }

    /**
     * @brief Projected shape of the element
     * Returns a reference, if the projection returns a reference (e.g. util::Identity), to avoid copying the shape
     * 
     * @return result of the projection
     */
    decltype(auto) getPolygon() const noexcept {
        return shapeProjection(this->element);
    }

    const T & getElement() const noexcept {
        return this->element;
    }
};

template<typename T>
concept IBoundingBoxWrapper = requires(T t){
    {t.getBoundingBox()} -> std::convertible_to<Rectangle<fishnet::math::DEFAULT_NUMERIC>>;
    {t.getPolygon()} -> fishnet::geometry::Shape;
    typename T::element_type;
    typename T::geometry_type;
};

namespace __impl {

/**
 * @brief Extent of a bounding box along the x-axis
 */
struct HorizontalAxis {
    static auto extent(const IBoundingBoxWrapper auto & wrapper) noexcept {
        return std::pair{wrapper.getBoundingBox().left(), wrapper.getBoundingBox().right()};
    }
};

/**
 * @brief Extent of a bounding box along the y-axis, from top to bottom
 */
struct VerticalAxis {
    static auto extent(const IBoundingBoxWrapper auto & wrapper) noexcept {
        // negated, so that ascending extents go from top to bottom
        return std::pair{-wrapper.getBoundingBox().top(), -wrapper.getBoundingBox().bottom()};
    }
};
}  // namespace __impl

/**
 * @brief Comparator for sorting BoundingBoxWrappers ascending by their extent (start, end) along an axis
 * Ties in the extent are broken by address, so distinct wrappers with the same extent are not equivalent in a sweep line status.
 *
 * @tparam BBWrapper
 * @tparam Axis maps a wrapper to its extent
 */
template<IBoundingBoxWrapper BBWrapper, class Axis>
struct AABBOrdering {
    using axis = Axis;

    bool operator()(const BBWrapper & lhs, const BBWrapper & rhs) const noexcept {
        auto lhsExtent = Axis::extent(lhs);
        auto rhsExtent = Axis::extent(rhs);
        if(lhsExtent != rhsExtent)
            return lhsExtent < rhsExtent;
        return std::less<const BBWrapper *>{}(&lhs,&rhs);
    }
};

/**
 * @brief Comparator for sorting BoundingBoxWrappers according to top-most position of the bounding box
 */
template<IBoundingBoxWrapper BBWrapper>
using VerticalAABBOrdering = AABBOrdering<BBWrapper,__impl::VerticalAxis>;

/**
 * @brief Comparator for sorting BoundingBoxWrappers according to left-most position of the bounding box
 */
template<IBoundingBoxWrapper BBWrapper>
using HorizontalAABBOrdering = AABBOrdering<BBWrapper,__impl::HorizontalAxis>;

/**
 * @brief Describes which wrappers of a range sorted by Ordering overlap with a given wrapper along the ordering
 * Candidates are all wrappers, whose start lies inside the window of the given wrapper.
 * The window spans from start - maxExtent to end of the given bounding box,
 * where maxExtent is the largest extent of all bounding boxes the query was constructed with.
 * The overlap predicate selects the overlapping wrappers among the candidates.
 *
 * @tparam BBWrapper bounding box wrapper type
 * @tparam Ordering AABBOrdering of the range (e.g. HorizontalAABBOrdering or VerticalAABBOrdering)
 */
template<IBoundingBoxWrapper BBWrapper, class Ordering>
class AABBOverlapQuery {
private:
    using Axis = typename Ordering::axis;
    fishnet::math::DEFAULT_NUMERIC maxExtent;

public:
    /**
     * @brief Construct a new query
     *
     * @param wrappers all wrappers, which may be queried or contained in the sorted range
     */
    explicit AABBOverlapQuery(const util::forward_range_of<BBWrapper> auto & wrappers) noexcept
        :maxExtent(std::ranges::fold_left(wrappers, fishnet::math::DEFAULT_NUMERIC{0}, [](auto currentMax, const BBWrapper & wrapper){
            auto [start,end] = Axis::extent(wrapper);
            return std::max(currentMax, end - start);
        })){}

    /**
     * @brief Start of the extent of a wrapper along the ordering, a range sorted by Ordering is sorted ascending by it
     *
     * @param wrapper
     * @return fishnet::math::DEFAULT_NUMERIC
     */
    static fishnet::math::DEFAULT_NUMERIC startOf(const BBWrapper & wrapper) noexcept {
        return Axis::extent(wrapper).first;
    }

    /**
     * @brief Range of starts, which candidates for an overlap with the given wrapper can have
     *
     * @param wrapper
     * @return std::pair of the lowest and highest start
     */
    auto window(const BBWrapper & wrapper) const noexcept {
        auto [start,end] = Axis::extent(wrapper);
        return std::pair{start - maxExtent, end};
    }

    /**
     * @brief Predicate selecting the candidates, which overlap with the given wrapper (excluding the wrapper itself)
     *
     * @param wrapper
     * @return predicate on wrapper pointers
     */
    auto overlaps(const BBWrapper * wrapper) const noexcept {
        return [wrapper, start = Axis::extent(*wrapper).first](const BBWrapper * other){
            return other != wrapper && Axis::extent(*other).second >= start;
        };
    }
};
} // namespace fishnet::geometry