#include "core/assertions.h"
#include "core/errors.h"
#include "core/pass_analysis.h"
#include <renderdoc_replay.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <nlohmann/json.hpp>

using namespace renderdoc::core;

TEST(AnalysisCore, ReadWriteUsageIncludesEveryShaderStage) {
    for (auto usage : {::ResourceUsage::VS_RWResource, ::ResourceUsage::HS_RWResource,
                       ::ResourceUsage::DS_RWResource, ::ResourceUsage::GS_RWResource,
                       ::ResourceUsage::PS_RWResource, ::ResourceUsage::CS_RWResource,
                       ::ResourceUsage::TS_RWResource, ::ResourceUsage::MS_RWResource,
                       ::ResourceUsage::All_RWResource}) {
        EXPECT_TRUE(isReadUsage(usage));
        EXPECT_TRUE(isWriteUsage(usage));
    }
    EXPECT_TRUE(isReadUsage(::ResourceUsage::All_Constants));
    EXPECT_TRUE(isWriteUsage(::ResourceUsage::StreamOut));
    EXPECT_FALSE(isWriteUsage(::ResourceUsage::PS_Resource));
    EXPECT_FALSE(isReadUsage(::ResourceUsage::Barrier));
}

TEST(AnalysisCore, DependencyUsesExecutionOrderAndUavReadWrite) {
    const std::vector<PassRange> passes = {
        {"Consumer", 50, 60, 51, false},
        {"Producer", 10, 20, 11, false},
        {"Compute", 30, 40, 31, false},
    };
    const auto graph = buildPassDependencies(passes, {
        {100, 55, ::ResourceUsage::PS_Resource},
        {200, 35, ::ResourceUsage::CS_RWResource},
        {100, 15, ::ResourceUsage::CS_RWResource},
        {100, 35, ::ResourceUsage::CS_RWResource},
        {200, 55, ::ResourceUsage::PS_Resource},
        {999, 15, ::ResourceUsage::CopyDst},
    });
    ASSERT_EQ(graph.edgeCount, 3u);
    bool producerToCompute = false, computeToConsumer = false;
    for (const auto& edge : graph.edges) {
        EXPECT_NE(edge.srcPass, "Consumer");
        EXPECT_NE(edge.srcPass, edge.dstPass);
        EXPECT_EQ(std::count(edge.sharedResources.begin(), edge.sharedResources.end(), 999u), 0);
        if (edge.srcPass == "Producer" && edge.dstPass == "Compute") producerToCompute = true;
        if (edge.srcPass == "Compute" && edge.dstPass == "Consumer") {
            computeToConsumer = true;
            EXPECT_EQ(edge.sharedResources, (std::vector<renderdoc::core::ResourceId>{100, 200}));
        }
    }
    EXPECT_TRUE(producerToCompute);
    EXPECT_TRUE(computeToConsumer);
}

TEST(AnalysisCore, NoFutureWriterSelfOrUnrelatedEdges) {
    const std::vector<PassRange> passes = {
        {"Read", 10, 20, 11, false}, {"Write", 30, 40, 31, false},
    };
    const auto graph = buildPassDependencies(passes, {
        {100, 15, ::ResourceUsage::PS_Resource},
        {100, 35, ::ResourceUsage::CS_RWResource},
        {200, 15, ::ResourceUsage::CopyDst},
        {200, 16, ::ResourceUsage::PS_Resource},
        {300, 35, ::ResourceUsage::PS_Resource},
        {0, 15, ::ResourceUsage::CopyDst}, {0, 35, ::ResourceUsage::PS_Resource},
    });
    EXPECT_TRUE(graph.edges.empty());
}

TEST(AnalysisCore, TriangleEstimateIncludesInstancesWithoutInventingWork) {
    EXPECT_EQ(estimateTriangles(300, 4), 400u);
    EXPECT_EQ(estimateTriangles(300, 0), 0u);
    EXPECT_EQ(estimateTriangles(4, 3), 3u);
    EXPECT_EQ(estimateTriangles(0xffffffffu, 3), 0xffffffffull);
}

TEST(AnalysisCore, StateAssertionResolvesSameScalarPathsForAllFrontends) {
    const nlohmann::json state = {
        {"topology", "TriangleList"},
        {"blend", {{"targets", nlohmann::json::array({{{"writeMask", 15}, {"enabled", true}}})}}},
        {"viewport", {{"minDepth", 0.0}}},
        {"unsupported", nullptr},
        {"empty", ""},
    };
    EXPECT_TRUE(assertStateValue(state, "topology", "TriangleList").pass);
    EXPECT_FALSE(assertStateValue(state, "topology", "LineList").pass);
    EXPECT_TRUE(assertStateValue(state, "blend.targets[0].writeMask", "15").pass);
    EXPECT_TRUE(assertStateValue(state, "blend.targets.0.enabled", "TRUE").pass);
    EXPECT_TRUE(assertStateValue(state, "viewport.minDepth", "0.0").pass);
    EXPECT_TRUE(assertStateValue(state, "empty", "").pass);
    for (const auto& path : {"", "missing", "unsupported", "blend", "topology.x",
                             "blend.targets[1]", "blend.targets[-1]", "blend.targets[0x]",
                             "blend.targets[0]junk", "blend.targets[0].", "blend..targets",
                             "blend.targets[9999999999999999999999999999999999]"}) {
        EXPECT_THROW(assertStateValue(state, path, ""), CoreError) << path;
    }
}
