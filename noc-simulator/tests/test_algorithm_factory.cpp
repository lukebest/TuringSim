#include <gtest/gtest.h>
#include "AlgorithmFactory.h"

TEST(AlgorithmFactoryTest, CreatesKnownAlgorithms) {
    const auto& factory = AlgorithmFactory::instance();

    auto algo = factory.create("ShortestPathRouting");
    EXPECT_NE(algo, nullptr);

    algo = factory.create("GreedyManhattanRouting");
    EXPECT_NE(algo, nullptr);

    algo = factory.create("GreedyLifetimeRouting");
    EXPECT_NE(algo, nullptr);
}

TEST(AlgorithmFactoryTest, ThrowsOnUnknown) {
    const auto& factory = AlgorithmFactory::instance();
    EXPECT_THROW(factory.create("NonexistentAlgo"), std::runtime_error);
}

TEST(AlgorithmFactoryTest, ShortNames) {
    const auto& factory = AlgorithmFactory::instance();
    EXPECT_EQ(factory.getShortName("ShortestPathRouting"), "shortest_path");
    EXPECT_EQ(factory.getShortName("GreedyManhattanRouting"), "manhattan");
    EXPECT_EQ(factory.getShortName("GreedyLifetimeRouting"), "lifetime");
}

TEST(AlgorithmFactoryTest, ExistsCheck) {
    const auto& factory = AlgorithmFactory::instance();
    EXPECT_TRUE(factory.exists("ShortestPathRouting"));
    EXPECT_FALSE(factory.exists("FakeAlgo"));
}

TEST(AlgorithmFactoryTest, CreatorReturnsFreshInstances) {
    const auto& factory = AlgorithmFactory::instance();
    auto creator = factory.getCreator("ShortestPathRouting");

    auto a1 = creator();
    auto a2 = creator();
    EXPECT_NE(a1.get(), a2.get());
}
