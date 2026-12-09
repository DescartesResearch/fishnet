#pragma once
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

    auto getPolygon() const noexcept {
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

/**
 * @brief Comparator for sorting BoundingBoxWrappers according to top-most position of the bounding box
 * Ties in (top, bottom) are broken by address, so distinct wrappers with the same vertical extent are not equivalent in a sweep line status.
 *
 * @tparam BBWrapper
 */
template<IBoundingBoxWrapper BBWrapper>
struct VerticalAABBOrdering{
    bool operator()(const BBWrapper & lhs, const BBWrapper & rhs) const noexcept {
        if(lhs.getBoundingBox().top() != rhs.getBoundingBox().top())
            return lhs.getBoundingBox().top() > rhs.getBoundingBox().top();
        if(lhs.getBoundingBox().bottom() != rhs.getBoundingBox().bottom())
            return lhs.getBoundingBox().bottom() > rhs.getBoundingBox().bottom();
        return std::less<const BBWrapper *>{}(&lhs,&rhs);
    }
};

/**
 * @brief Comparator for sorting BoundingBoxWrappers according to left-most position of the bounding box
 * Ties in (left, right) are broken by address, so distinct wrappers with the same horizontal extent are not equivalent in a sweep line status.
 *
 * @tparam BBWrapper
 */
template<IBoundingBoxWrapper BBWrapper>
struct HorizontalAABBOrdering {
    bool operator()(const BBWrapper & lhs, const BBWrapper & rhs) const noexcept {
        if(lhs.getBoundingBox().left() != rhs.getBoundingBox().left())
            return lhs.getBoundingBox().left() < rhs.getBoundingBox().left();
        if(lhs.getBoundingBox().right() != rhs.getBoundingBox().right())
            return lhs.getBoundingBox().right() < rhs.getBoundingBox().right();
        return std::less<const BBWrapper *>{}(&lhs,&rhs);
    }
};
}