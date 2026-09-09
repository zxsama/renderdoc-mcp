#include <gtest/gtest.h>
#include "core/types.h"
#include <map>
#include <set>

using namespace renderdoc::core;

TEST(PassAnalysisUnit, PassRangeDefaultValues) {
    PassRange pr;
    EXPECT_EQ(pr.name, "");
    EXPECT_EQ(pr.beginEventId, 0u);
    EXPECT_EQ(pr.endEventId, 0u);
    EXPECT_EQ(pr.firstDrawEventId, 0u);
    EXPECT_FALSE(pr.synthetic);
}

TEST(PassAnalysisUnit, AttachmentInfoDefaultValues) {
    AttachmentInfo ai;
    EXPECT_EQ(ai.resourceId, 0u);
    EXPECT_EQ(ai.width, 0u);
    EXPECT_EQ(ai.height, 0u);
    EXPECT_EQ(ai.format, "");
}

// ---- Wave assignment tests ----

struct WaveTarget {
    uint64_t resourceId;
    std::set<int> writtenByPasses;
};

static std::map<uint64_t, uint32_t> assignWaves(
    const std::set<uint64_t>& unusedSet,
    const std::vector<WaveTarget>& targets,
    const std::map<uint64_t, std::set<int>>& readers)
{
    std::map<uint64_t, uint32_t> waveMap;
    std::set<uint64_t> remaining = unusedSet;
    uint32_t wave = 1;

    std::map<int, std::set<uint64_t>> passWrites;
    for (const auto& t : targets) {
        if (unusedSet.count(t.resourceId))
            for (int pi : t.writtenByPasses)
                passWrites[pi].insert(t.resourceId);
    }

    while (!remaining.empty()) {
        std::set<uint64_t> thisWave;
        for (auto rid : remaining) {
            bool hasRemainingConsumer = false;
            auto it = readers.find(rid);
            if (it != readers.end()) {
                for (int pi : it->second) {
                    auto pw = passWrites.find(pi);
                    if (pw != passWrites.end()) {
                        for (auto wrid : pw->second) {
                            if (remaining.count(wrid) && wrid != rid) {
                                hasRemainingConsumer = true;
                                break;
                            }
                        }
                    }
                    if (hasRemainingConsumer) break;
                }
            }
            if (!hasRemainingConsumer)
                thisWave.insert(rid);
        }
        if (thisWave.empty()) {
            for (auto rid : remaining) waveMap[rid] = wave;
            remaining.clear();
        } else {
            for (auto rid : thisWave) {
                waveMap[rid] = wave;
                remaining.erase(rid);
            }
            wave++;
        }
    }
    return waveMap;
}

TEST(PassAnalysisUnit, WaveAssignment_AllLive) {
    std::set<uint64_t> unused;
    std::vector<WaveTarget> targets = {{100, {0}}, {200, {1}}};
    std::map<uint64_t, std::set<int>> readers;
    auto waves = assignWaves(unused, targets, readers);
    EXPECT_EQ(waves.size(), 0u);
}

TEST(PassAnalysisUnit, WaveAssignment_SingleUnused) {
    std::set<uint64_t> unused = {200};
    std::vector<WaveTarget> targets = {{100, {0}}, {200, {1}}};
    std::map<uint64_t, std::set<int>> readers;
    auto waves = assignWaves(unused, targets, readers);
    ASSERT_EQ(waves.size(), 1u);
    EXPECT_EQ(waves[200], 1u);
}

TEST(PassAnalysisUnit, WaveAssignment_ChainedDead) {
    std::set<uint64_t> unused = {100, 200};
    std::vector<WaveTarget> targets = {{100, {0}}, {200, {1}}};
    std::map<uint64_t, std::set<int>> readers = {{100, {1}}};
    auto waves = assignWaves(unused, targets, readers);
    ASSERT_EQ(waves.size(), 2u);
    EXPECT_EQ(waves[200], 1u);
    EXPECT_EQ(waves[100], 2u);
}
