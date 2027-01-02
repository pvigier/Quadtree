#pragma once

#include <cassert>
#include <algorithm>
#include <array>
#include <memory>
#include <type_traits>
#include <vector>
#include "Box.h"

namespace quadtree
{

template<typename T, typename GetBox, typename Equal = std::equal_to<T>, typename Float = float>
class Quadtree
{
    static_assert(std::is_convertible_v<std::invoke_result_t<GetBox, const T&>, Box<Float>>,
        "GetBox must be a callable of signature Box<Float>(const T&)");
    static_assert(std::is_convertible_v<std::invoke_result_t<Equal, const T&, const T&>, bool>,
        "Equal must be a callable of signature bool(const T&, const T&)");
    static_assert(std::is_arithmetic_v<Float>);

public:
    Quadtree(const Box<Float>& box, const GetBox& getBox = GetBox(),
        const Equal& equal = Equal()) :
        mBox(box), mRoot(std::make_unique<Node>()), mGetBox(getBox), mEqual(equal)
    {

    }

    void add(const T& value)
    {
        add(mRoot.get(), 0, mBox, value, mGetBox(value));
    }

    void remove(const T& value)
    {
        remove(mRoot.get(), mBox, value, mGetBox(value));
    }

    std::vector<T> query(const Box<Float>& box) const
    {
        auto values = std::vector<T>();
        query(mRoot.get(), mBox, box, values);
        return values;
    }

    std::vector<std::pair<T, T>> findAllIntersections() const
    {
        auto intersections = std::vector<std::pair<T, T>>();
        if (isLeaf(mRoot.get()))
        {
            const auto count = mRoot->values.size();
            if (count <= 1)
                return intersections;
            if (count <= Threshold)
            {
                std::array<Bounds, Threshold> localBounds;
                for (auto k = std::size_t(0); k < count; ++k)
                    localBounds[k] = toBounds(mGetBox(mRoot->values[k]));
                for (auto i = std::size_t(0); i < count; ++i)
                {
                    const auto bi = localBounds[i];
                    for (auto j = std::size_t(0); j < i; ++j)
                    {
                        if (intersects(bi, localBounds[j]))
                            intersections.emplace_back(mRoot->values[i], mRoot->values[j]);
                    }
                }
                return intersections;
            }
        }
        auto scratchBounds = std::vector<Bounds>();
        auto scratchValues = std::vector<const T*>();
        findAllIntersections(mRoot.get(), mBox, 0, 0, scratchBounds, scratchValues, intersections);
        return intersections;
    }

    Box<Float> getBox() const 
    {
        return mBox;
    }
    
private:
    static constexpr auto Threshold = std::size_t(16);
    static constexpr auto MaxDepth = std::size_t(8);

    struct Bounds
    {
        Float left;
        Float top;
        Float right;
        Float bottom;
    };

    struct Node
    {
        std::array<std::unique_ptr<Node>, 4> children;
        std::vector<T> values;
    };

    Box<Float> mBox;
    std::unique_ptr<Node> mRoot;
    GetBox mGetBox;
    Equal mEqual;

    static constexpr Bounds toBounds(const Box<Float>& box) noexcept
    {
        return Bounds{box.left, box.top, box.getRight(), box.getBottom()};
    }

    static constexpr bool intersects(const Bounds& a, const Bounds& b) noexcept
    {
        return !((a.left >= b.right) | (a.right <= b.left) |
            (a.top >= b.bottom) | (a.bottom <= b.top));
    }

    bool isLeaf(const Node* node) const
    {
        return !static_cast<bool>(node->children[0]);
    }

    Box<Float> computeBox(const Box<Float>& box, int i) const
    {
        assert(i >= 0 && i < 4 && "Invalid child index");
        auto childSize = box.getSize() / static_cast<Float>(2);
        auto origin = Vector2<Float>(
            ((i & 1) != 0) ? box.left + childSize.x : box.left,
            ((i & 2) != 0) ? box.top + childSize.y : box.top);
        return Box<Float>(origin, childSize);
    }

    static int getQuadrant(const Vector2<Float>& center, const Box<Float>& valueBox) noexcept
    {
        const auto x = (valueBox.getRight() < center.x) ? 0 : ((valueBox.left >= center.x) ? 1 : -1);
        const auto y = (valueBox.getBottom() < center.y) ? 0 : ((valueBox.top >= center.y) ? 2 : -1);
        return (x >= 0 && y >= 0) ? (x | y) : -1;
    }

    int getQuadrant(const Box<Float>& nodeBox, const Box<Float>& valueBox) const
    {
        return getQuadrant(nodeBox.getCenter(), valueBox);
    }

    void add(Node* node, std::size_t depth, Box<Float> box, const T& value, const Box<Float>& valueBox)
    {
        while (true)
        {
            assert(node != nullptr);
            assert(box.contains(valueBox));
            if (isLeaf(node))
            {
                // Insert the value in this node if possible
                if (depth >= MaxDepth || node->values.size() < Threshold)
                {
                    node->values.push_back(value);
                    return;
                }
                // Otherwise, we split and continue into the appropriate child
                split(node, box);
            }
            const auto i = getQuadrant(box, valueBox);
            // Add the value in a child if the value is entirely contained in it
            if (i != -1)
            {
                node = node->children[static_cast<std::size_t>(i)].get();
                ++depth;
                box = computeBox(box, i);
            }
            // Otherwise, we add the value in the current node
            else
            {
                node->values.push_back(value);
                return;
            }
        }
    }

    void split(Node* node, const Box<Float>& box)
    {
        assert(node != nullptr);
        assert(isLeaf(node) && "Only leaves can be split");
        // Create children
        for (auto& child : node->children)
            child = std::make_unique<Node>();
        // Assign values to children and compact remaining values in place
        const auto center = box.getCenter();
        auto writeIdx = std::size_t(0);
        for (auto readIdx = std::size_t(0); readIdx < node->values.size(); ++readIdx)
        {
            const auto i = getQuadrant(center, mGetBox(node->values[readIdx]));
            if (i != -1)
                node->children[static_cast<std::size_t>(i)]->values.push_back(std::move(node->values[readIdx]));
            else
            {
                if (writeIdx != readIdx)
                    node->values[writeIdx] = std::move(node->values[readIdx]);
                ++writeIdx;
            }
        }
        node->values.erase(node->values.begin() + static_cast<std::ptrdiff_t>(writeIdx), node->values.end());
    }

    bool remove(Node* node, const Box<Float>& box, const T& value, const Box<Float>& valueBox)
    {
        assert(node != nullptr);
        assert(box.contains(valueBox));
        if (isLeaf(node))
        {
            // Remove the value from node
            removeValue(node, value);
            return true;
        }
        else
        {
            // Remove the value in a child if the value is entirely contained in it
            const auto i = getQuadrant(box, valueBox);
            if (i != -1)
            {
                if (remove(node->children[static_cast<std::size_t>(i)].get(), computeBox(box, i), value, valueBox))
                    return tryMerge(node);
            }
            // Otherwise, we remove the value from the current node
            else
                removeValue(node, value);
            return false;
        }
    }

    void removeValue(Node* node, const T& value)
    {
        // Find the value in node->values
        auto it = std::find_if(std::begin(node->values), std::end(node->values),
            [this, &value](const auto& rhs){ return mEqual(value, rhs); });
        assert(it != std::end(node->values) && "Trying to remove a value that is not present in the node");
        // Swap with the last element and pop back
        *it = std::move(node->values.back());
        node->values.pop_back();
    }

    bool tryMerge(Node* node)
    {
        assert(node != nullptr);
        assert(!isLeaf(node) && "Only interior nodes can be merged");
        auto nbValues = node->values.size();
        for (const auto& child : node->children)
        {
            if (!isLeaf(child.get()))
                return false;
            nbValues += child->values.size();
        }
        if (nbValues <= Threshold)
        {
            node->values.reserve(nbValues);
            // Merge the values of all the children
            for (const auto& child : node->children)
            {
                for (const auto& value : child->values)
                    node->values.push_back(value);
            }
            // Remove the children
            for (auto& child : node->children)
                child.reset();
            return true;
        }
        else
            return false;
    }

    void query(Node* node, const Box<Float>& box, const Box<Float>& queryBox, std::vector<T>& values) const
    {
        assert(node != nullptr);
        assert(queryBox.intersects(box));
        for (const auto& value : node->values)
        {
            if (queryBox.intersects(mGetBox(value)))
                values.push_back(value);
        }
        if (!isLeaf(node))
        {
            for (auto i = std::size_t(0); i < node->children.size(); ++i)
            {
                auto childBox = computeBox(box, static_cast<int>(i));
                if (queryBox.intersects(childBox))
                    query(node->children[i].get(), childBox, queryBox, values);
            }
        }
    }

    void findLeafIntersections(const std::vector<T>& values, const Bounds* nodeBounds,
        std::size_t ancBegin, std::size_t ancEnd,
        const std::vector<Bounds>& scratchBounds, const std::vector<const T*>& scratchValues,
        std::vector<std::pair<T, T>>& intersections) const
    {
        const auto count = values.size();
        // Find intersections between values stored in this leaf
        for (auto i = std::size_t(0); i < count; ++i)
        {
            const auto bi = nodeBounds[i];
            for (auto j = std::size_t(0); j < i; ++j)
            {
                if (intersects(bi, nodeBounds[j]))
                    intersections.emplace_back(values[i], values[j]);
            }
        }
        // Find intersections between active ancestors and values stored in this leaf
        for (auto a = ancBegin; a < ancEnd; ++a)
        {
            const auto ba = scratchBounds[a];
            const auto& ancVal = *scratchValues[a];
            for (auto j = std::size_t(0); j < count; ++j)
            {
                if (intersects(ba, nodeBounds[j]))
                    intersections.emplace_back(ancVal, values[j]);
            }
        }
    }

    void findAllIntersections(const Node* node, const Box<Float>& box,
        std::size_t ancBegin, std::size_t ancEnd,
        std::vector<Bounds>& scratchBounds, std::vector<const T*>& scratchValues,
        std::vector<std::pair<T, T>>& intersections) const
    {
        const auto count = node->values.size();
        if (isLeaf(node))
        {
            if (count == 0)
                return;
            if (count <= Threshold)
            {
                std::array<Bounds, Threshold> localBounds;
                for (auto k = std::size_t(0); k < count; ++k)
                    localBounds[k] = toBounds(mGetBox(node->values[k]));
                findLeafIntersections(node->values, localBounds.data(), ancBegin, ancEnd,
                    scratchBounds, scratchValues, intersections);
                return;
            }
            const auto nodeBegin = ancEnd;
            scratchBounds.resize(nodeBegin + count);
            for (auto k = std::size_t(0); k < count; ++k)
                scratchBounds[nodeBegin + k] = toBounds(mGetBox(node->values[k]));
            findLeafIntersections(node->values, scratchBounds.data() + nodeBegin, ancBegin, ancEnd,
                scratchBounds, scratchValues, intersections);
            scratchBounds.resize(ancEnd);
            return;
        }

        const auto nodeBegin = ancEnd;
        const auto nodeEnd = nodeBegin + count;
        if (count > 0)
        {
            scratchBounds.resize(nodeEnd);
            scratchValues.resize(nodeEnd);
            for (auto k = std::size_t(0); k < count; ++k)
            {
                const auto& value = node->values[k];
                scratchBounds[nodeBegin + k] = toBounds(mGetBox(value));
                scratchValues[nodeBegin + k] = &value;
            }
            // Find intersections between values stored in this node
            for (auto i = nodeBegin; i < nodeEnd; ++i)
            {
                const auto bi = scratchBounds[i];
                for (auto j = nodeBegin; j < i; ++j)
                {
                    if (intersects(bi, scratchBounds[j]))
                        intersections.emplace_back(*scratchValues[i], *scratchValues[j]);
                }
            }
            // Find intersections between active ancestors and values stored in this node
            for (auto a = ancBegin; a < ancEnd; ++a)
            {
                const auto ba = scratchBounds[a];
                const auto& ancVal = *scratchValues[a];
                for (auto j = nodeBegin; j < nodeEnd; ++j)
                {
                    if (intersects(ba, scratchBounds[j]))
                        intersections.emplace_back(ancVal, *scratchValues[j]);
                }
            }
        }
        const auto hasCandidates = (ancBegin < nodeEnd);
        for (auto i = std::size_t(0); i < node->children.size(); ++i)
        {
            const auto* child = node->children[i].get();
            if (isLeaf(child) && child->values.empty())
                continue;
            const auto childBox = computeBox(box, static_cast<int>(i));
            const auto childAncBegin = nodeEnd;
            if (hasCandidates)
            {
                const auto childBounds = toBounds(childBox);
                for (auto a = ancBegin; a < nodeEnd; ++a)
                {
                    if (intersects(scratchBounds[a], childBounds))
                    {
                        scratchBounds.push_back(scratchBounds[a]);
                        scratchValues.push_back(scratchValues[a]);
                    }
                }
            }
            const auto childAncEnd = scratchBounds.size();
            findAllIntersections(child, childBox, childAncBegin, childAncEnd,
                scratchBounds, scratchValues, intersections);
            scratchBounds.resize(nodeEnd);
            scratchValues.resize(nodeEnd);
        }
        scratchBounds.resize(ancEnd);
        scratchValues.resize(ancEnd);
    }
};

}
