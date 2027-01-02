#include <random>
#include "gtest/gtest.h"
#include "Quadtree.h"

using namespace quadtree;

struct Node
{
    Box<float> box;
    std::size_t id;
};

std::vector<Node> generateRandomNodes(std::size_t n)
{
    auto generator = std::default_random_engine();
    auto originDistribution = std::uniform_real_distribution(0.0f, 1.0f);
    auto sizeDistribution = std::uniform_real_distribution(0.0f, 0.01f);
    auto nodes = std::vector<Node>(n);
    for (auto i = std::size_t(0); i < n; ++i)
    {
        nodes[i].box.left = originDistribution(generator);
        nodes[i].box.top = originDistribution(generator);
        nodes[i].box.width = std::min(1.0f - nodes[i].box.left, sizeDistribution(generator));
        nodes[i].box.height = std::min(1.0f - nodes[i].box.top, sizeDistribution(generator));
        nodes[i].id = i;
    }
    return nodes;
}

std::vector<Node*> query(const Box<float>& box, std::vector<Node>& nodes, const std::vector<bool>& removed)
{
    auto intersections = std::vector<Node*>();
    for (auto& n : nodes)
    {
        if (removed.size() == 0 || !removed[n.id])
        {
            if (box.intersects(n.box))
                intersections.push_back(&n);
        }
    }
    return intersections;
}

std::vector<std::pair<Node*, Node*>> findAllIntersections(std::vector<Node>& nodes, const std::vector<bool>& removed)
{
    auto intersections = std::vector<std::pair<Node*, Node*>>();
    for (auto i = std::size_t(0); i < nodes.size(); ++i)
    {
        if (removed.size() == 0 || !removed[i])
        {
            for (auto j = std::size_t(0); j < i; ++j)
            {
                if (removed.size() == 0 || !removed[j])
                {
                    if (nodes[i].box.intersects(nodes[j].box))
                        intersections.emplace_back(&nodes[i], &nodes[j]);
                }
            }
        }
    }
    return intersections;
}

bool checkIntersections(std::vector<Node*> nodes1, std::vector<Node*> nodes2)
{
    if (nodes1.size() != nodes2.size())
        return false;
    std::sort(std::begin(nodes1), std::end(nodes1));
    std::sort(std::begin(nodes2), std::end(nodes2));
    return nodes1 == nodes2;
}

bool checkIntersections(std::vector<std::pair<Node*, Node*>> intersections1,
    std::vector<std::pair<Node*, Node*>> intersections2)
{
    if (intersections1.size() != intersections2.size())
        return false;
    for (auto& intersection : intersections1)
    {
        if (intersection.first >= intersection.second)
            std::swap(intersection.first, intersection.second);
    }
    for (auto& intersection : intersections2)
    {
        if (intersection.first >= intersection.second)
            std::swap(intersection.first, intersection.second);
    }
    std::sort(std::begin(intersections1), std::end(intersections1));
    std::sort(std::begin(intersections2), std::end(intersections2));
    return intersections1 == intersections2;
}

class QuadtreeTest : public ::testing::TestWithParam<std::size_t>
{
protected:
    QuadtreeTest()
    {

    }

    ~QuadtreeTest() override
    {

    }
};

TEST_P(QuadtreeTest, AddAndQueryTest)
{
    auto n = GetParam();
    auto getBox = [](Node* node)
    {
        return node->box;
    };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = generateRandomNodes(n);
    // Add nodes to quadtree
    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);
    // Quadtree
    auto intersections1 = std::vector<std::vector<Node*>>(nodes.size());
    for (const auto& node : nodes)
        intersections1[node.id] = quadtree.query(node.box);
    // Brute force
    auto intersections2 = std::vector<std::vector<Node*>>(nodes.size());
    for (const auto& node : nodes)
        intersections2[node.id] = query(node.box, nodes, {});
    // Check
    for (const auto& node : nodes)
        ASSERT_TRUE(checkIntersections(intersections1[node.id], intersections2[node.id]));
}

TEST_P(QuadtreeTest, AddAndFindAllIntersectionsTest)
{
    auto n = GetParam();
    auto getBox = [](Node* node)
    {
        return node->box;
    };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = generateRandomNodes(n);
    // Add nodes to quadtree
    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);
    // Quadtree
    auto intersections1 = quadtree.findAllIntersections();
    // Brute force
    auto intersections2 = findAllIntersections(nodes, {});
    // Check
    ASSERT_TRUE(checkIntersections(intersections1, intersections2));
}

TEST_P(QuadtreeTest, AddRemoveAndQueryTest)
{
    auto n = GetParam();
    auto getBox = [](Node* node)
    {
        return node->box;
    };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = generateRandomNodes(n);
    // Add nodes to quadtree
    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);
    // Randomly remove some nodes
    auto generator = std::default_random_engine();
    auto deathDistribution = std::uniform_int_distribution(0, 1);
    auto removed = std::vector<bool>(nodes.size());
    std::generate(std::begin(removed), std::end(removed),
        [&generator, &deathDistribution](){ return deathDistribution(generator); });
    for (auto& node : nodes)
    {
        if (removed[node.id])
            quadtree.remove(&node);
    }
    // Quadtree
    auto intersections1 = std::vector<std::vector<Node*>>(n);
    for (const auto& node : nodes)
    {
        if (!removed[node.id])
            intersections1[node.id] = quadtree.query(node.box);
    }
    // Brute force
    auto intersections2 = std::vector<std::vector<Node*>>(n);
    for (const auto& node : nodes)
    {
        if (!removed[node.id])
            intersections2[node.id] = query(node.box, nodes, removed);
    }
    // Check
    for (const auto& node : nodes)
    {
        if (!removed[node.id])
        {
            ASSERT_TRUE(checkIntersections(intersections1[node.id], intersections2[node.id]));
        }
    }
}

TEST_P(QuadtreeTest, AddRemoveAndFindAllIntersectionsTest)
{
    auto n = GetParam();
    auto getBox = [](Node* node)
    {
        return node->box;
    };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = generateRandomNodes(n);
    // Add nodes to quadtree
    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);
    // Randomly remove some nodes
    auto generator = std::default_random_engine();
    auto deathDistribution = std::uniform_int_distribution(0, 1);
    auto removed = std::vector<bool>(nodes.size());
    std::generate(std::begin(removed), std::end(removed),
        [&generator, &deathDistribution](){ return deathDistribution(generator); });
    for (auto& node : nodes)
    {
        if (removed[node.id])
            quadtree.remove(&node);
    }
    // Quadtree
    auto intersections1 = quadtree.findAllIntersections();
    // Brute force
    auto intersections2 = findAllIntersections(nodes, removed);
    // Check
    ASSERT_TRUE(checkIntersections(intersections1, intersections2));
}

INSTANTIATE_TEST_CASE_P(SmallValues, QuadtreeTest, ::testing::Range(1ul, 200ul));
INSTANTIATE_TEST_CASE_P(Power10, QuadtreeTest, ::testing::Values(1, 10, 100, 1000, 10000));

TEST(QuadtreeEdgeCases, EmptyAndSingleLeafIntersections)
{
    auto getBox = [](Node* node) { return node->box; };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    for (std::size_t n : {std::size_t(0), std::size_t(1), std::size_t(2), std::size_t(16)})
    {
        auto nodes = std::vector<Node>(n);
        for (auto i = std::size_t(0); i < n; ++i)
            nodes[i] = Node{Box(0.1f + 0.01f * static_cast<float>(i), 0.1f, 0.025f, 0.025f), i};
        auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
        for (auto& node : nodes)
            quadtree.add(&node);
        ASSERT_TRUE(checkIntersections(quadtree.findAllIntersections(), findAllIntersections(nodes, {})));
    }
}

TEST(QuadtreeEdgeCases, MaxDepthOverflowLeafAndAncestors)
{
    auto getBox = [](Node* node) { return node->box; };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = std::vector<Node>();
    auto id = std::size_t(0);
    // 24 colocated boxes force a leaf at MaxDepth=8 with count > Threshold (16)
    for (int k = 0; k < 24; ++k)
        nodes.push_back(Node{Box(0.125f, 0.125f, 0.0005f, 0.0005f), id++});
    // Ancestor boxes straddling centerlines and overlapping the deep cluster
    nodes.push_back(Node{Box(0.1f, 0.1f, 0.45f, 0.45f), id++});
    nodes.push_back(Node{Box(0.0f, 0.12f, 0.6f, 0.02f), id++});
    // Disjoint box in SE quadrant to verify ancestor pruning and empty-leaf skipping
    nodes.push_back(Node{Box(0.75f, 0.75f, 0.1f, 0.1f), id++});

    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);

    ASSERT_TRUE(checkIntersections(quadtree.findAllIntersections(), findAllIntersections(nodes, {})));
    for (const auto& node : nodes)
        ASSERT_TRUE(checkIntersections(quadtree.query(node.box), query(node.box, nodes, {})));
}

TEST(QuadtreeEdgeCases, QuadrantBoundariesTouchingAndDenseRoot)
{
    auto getBox = [](Node* node) { return node->box; };
    auto box = Box(0.0f, 0.0f, 1.0f, 1.0f);
    auto nodes = std::vector<Node>();
    auto id = std::size_t(0);
    // Boxes touching edges exactly (must not intersect) and sitting on 0.25/0.5/0.75 splits
    const float coords[] = {0.0f, 0.25f, 0.49f, 0.5f, 0.75f};
    for (float x : coords)
    {
        for (float y : coords)
        {
            nodes.push_back(Node{Box(x, y, 0.25f, 0.25f), id++});
            nodes.push_back(Node{Box(x, y, 0.01f, 0.01f), id++});
        }
    }
    // Boxes strictly on each side of x=0.5 and y=0.5 (all 4 quadrants + straddling)
    nodes.push_back(Node{Box(0.2f, 0.2f, 0.1f, 0.1f), id++});
    nodes.push_back(Node{Box(0.7f, 0.2f, 0.1f, 0.1f), id++});
    nodes.push_back(Node{Box(0.2f, 0.7f, 0.1f, 0.1f), id++});
    nodes.push_back(Node{Box(0.7f, 0.7f, 0.1f, 0.1f), id++});
    // Dense overlapping boxes kept in root node
    for (int k = 0; k < 20; ++k)
        nodes.push_back(Node{Box(0.1f + 0.005f * static_cast<float>(k), 0.1f, 0.7f, 0.7f), id++});

    auto quadtree = Quadtree<Node*, decltype(getBox)>(box, getBox);
    for (auto& node : nodes)
        quadtree.add(&node);

    ASSERT_TRUE(checkIntersections(quadtree.findAllIntersections(), findAllIntersections(nodes, {})));
    for (const auto& node : nodes)
        ASSERT_TRUE(checkIntersections(quadtree.query(node.box), query(node.box, nodes, {})));
}

TEST(QuadtreeEdgeCases, DoubleAndIntCoordinatesAndFullRemoveMerge)
{
    struct IntNode
    {
        Box<int> box;
        std::size_t id;
    };
    auto getIntBox = [](IntNode* node) { return node->box; };
    auto intNodes = std::vector<IntNode>();
    for (int i = 0; i < 40; ++i)
        intNodes.push_back(IntNode{Box<int>((i * 23) % 900, (i * 41) % 900, 64, 64), static_cast<std::size_t>(i)});
    auto intTree = Quadtree<IntNode*, decltype(getIntBox), std::equal_to<IntNode*>, int>(
        Box<int>(0, 0, 1024, 1024), getIntBox);
    for (auto& n : intNodes)
        intTree.add(&n);

    auto qtPairs = intTree.findAllIntersections();
    auto expectedCount = std::size_t(0);
    for (auto i = std::size_t(0); i < intNodes.size(); ++i)
    {
        for (auto j = std::size_t(0); j < i; ++j)
        {
            if (intNodes[i].box.intersects(intNodes[j].box))
                ++expectedCount;
        }
    }
    ASSERT_EQ(qtPairs.size(), expectedCount);

    // Remove all elements to verify full tryMerge back to empty leaf, then re-insert
    for (auto& n : intNodes)
        intTree.remove(&n);
    ASSERT_TRUE(intTree.findAllIntersections().empty());
    for (auto& n : intNodes)
        intTree.add(&n);
    ASSERT_EQ(intTree.findAllIntersections().size(), expectedCount);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}