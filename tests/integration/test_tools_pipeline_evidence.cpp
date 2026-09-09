#include <gtest/gtest.h>
#include "core/events.h"
#include "core/errors.h"
#include "core/pipeline.h"
#include "core/pass_analysis.h"
#include "core/resource_id.h"
#include "core/session.h"
#include "core/diff_session.h"
#include "mcp/serialization.h"
#include "mcp/tool_registry.h"
#include "mcp/tools/tools.h"
#include <renderdoc_replay.h>
#include <filesystem>
#include <limits>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {
using namespace renderdoc;

#ifdef _WIN32
void openPipelineCapture(core::Session* session) { session->open(TEST_RDC_PATH); }
bool openPipelineCaptureSEH(core::Session* session) {
    __try { openPipelineCapture(session); return true; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
#endif

class PipelineEvidenceTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* overridePath = std::getenv("RENDERDOC_EVIDENCE_CAPTURE");
        const char* capturePath = overridePath && *overridePath ? overridePath : TEST_RDC_PATH;
        if (!std::filesystem::exists(std::filesystem::u8path(capturePath))) { unavailable = "capture fixture missing"; return; }
        try {
#ifdef _WIN32
            if (overridePath && *overridePath) session.open(capturePath);
            else if (!openPipelineCaptureSEH(&session)) { unavailable = "native replay unavailable"; return; }
#else
            session.open(capturePath);
#endif
            draws = core::listDraws(session, "", (std::numeric_limits<uint32_t>::max)());
            if (draws.empty()) unavailable = "fixture contains no draw calls";
        } catch (const std::exception& error) { unavailable = error.what(); }
    }
    static void TearDownTestSuite() { session.close(); }
    void SetUp() override {
        if (!unavailable.empty()) GTEST_SKIP() << unavailable;
        core::gotoEvent(session, draws.front().eventId);
    }
    static core::Session session;
    static std::vector<core::EventInfo> draws;
    static std::string unavailable;
};
core::Session PipelineEvidenceTest::session;
std::vector<core::EventInfo> PipelineEvidenceTest::draws;
std::string PipelineEvidenceTest::unavailable;

TEST_F(PipelineEvidenceTest, FixedFunctionMatchesNativeReplayState) {
    const auto result = core::getPipelineState(session);
    ASSERT_TRUE(result.rasterizer);
    ASSERT_TRUE(result.depthStencil);
    ASSERT_TRUE(result.blend);
    ASSERT_TRUE(result.topology);
    auto* ctrl = session.controller();
    EXPECT_EQ(*result.topology, ToStr(ctrl->GetPipelineState().GetPrimitiveTopology()).c_str());
    std::string cullMode, depthFunction;
    bool depthEnabled = false, depthWrites = false;
    size_t scissorCount = 0;
    std::vector<uint32_t> masks;
    switch (ctrl->GetAPIProperties().pipelineType) {
        case GraphicsAPI::D3D11: {
            const auto& p = *ctrl->GetD3D11PipelineState();
            cullMode = ToStr(p.rasterizer.state.cullMode).c_str();
            depthFunction = ToStr(p.outputMerger.depthStencilState.depthFunction).c_str();
            depthEnabled = p.outputMerger.depthStencilState.depthEnable;
            depthWrites = p.outputMerger.depthStencilState.depthWrites;
            scissorCount = p.rasterizer.scissors.size();
            for (size_t i = 0; i < p.outputMerger.blendState.blends.size(); ++i)
                masks.push_back(p.outputMerger.blendState.blends[p.outputMerger.blendState.independentBlend ? i : 0].writeMask);
            EXPECT_FALSE(result.depthStencil->depthBoundsEnable.has_value());
            break;
        }
        case GraphicsAPI::D3D12: {
            const auto& p = *ctrl->GetD3D12PipelineState();
            cullMode = ToStr(p.rasterizer.state.cullMode).c_str();
            depthFunction = ToStr(p.outputMerger.depthStencilState.depthFunction).c_str();
            depthEnabled = p.outputMerger.depthStencilState.depthEnable;
            depthWrites = p.outputMerger.depthStencilState.depthWrites;
            scissorCount = p.rasterizer.scissors.size();
            for (size_t i = 0; i < p.outputMerger.blendState.blends.size(); ++i)
                masks.push_back(p.outputMerger.blendState.blends[p.outputMerger.blendState.independentBlend ? i : 0].writeMask);
            EXPECT_EQ(result.depthStencil->minDepthBounds, p.outputMerger.depthStencilState.minDepthBounds);
            break;
        }
        case GraphicsAPI::OpenGL: {
            const auto& p = *ctrl->GetGLPipelineState();
            cullMode = ToStr(p.rasterizer.state.cullMode).c_str();
            depthFunction = ToStr(p.depthState.depthFunction).c_str();
            depthEnabled = p.depthState.depthEnable; depthWrites = p.depthState.depthWrites;
            scissorCount = p.rasterizer.scissors.size();
            for (const auto& b : p.framebuffer.blendState.blends) masks.push_back(b.writeMask);
            EXPECT_EQ(result.rasterizer->depthClamp, p.rasterizer.state.depthClamp);
            break;
        }
        case GraphicsAPI::Vulkan: {
            const auto& p = *ctrl->GetVulkanPipelineState();
            cullMode = ToStr(p.rasterizer.cullMode).c_str();
            depthFunction = ToStr(p.depthStencil.depthFunction).c_str();
            depthEnabled = p.depthStencil.depthTestEnable; depthWrites = p.depthStencil.depthWriteEnable;
            scissorCount = p.viewportScissor.viewportScissors.size();
            for (const auto& b : p.colorBlend.blends) masks.push_back(b.writeMask);
            EXPECT_EQ(result.rasterizer->depthBiasEnable, p.rasterizer.depthBiasEnable);
            break;
        }
        default: FAIL() << "Unsupported fixture API";
    }
    EXPECT_EQ(result.rasterizer->cullMode, cullMode);
    EXPECT_EQ(result.depthStencil->depthEnable, depthEnabled);
    EXPECT_EQ(result.depthStencil->depthWrites, depthWrites);
    EXPECT_EQ(result.depthStencil->depthFunction, depthFunction);
    EXPECT_EQ(result.scissors.size(), scissorCount);
    ASSERT_EQ(result.blend->targets.size(), masks.size());
    for (size_t i = 0; i < masks.size(); ++i) {
        EXPECT_EQ(result.blend->targets[i].slot, i);
        EXPECT_EQ(result.blend->targets[i].writeMask, masks[i]);
    }
    // The generic API maps GL drawBuffers and preserves sparse output indices.
    // Vulkan resolve attachments come after color attachments; each reported
    // color slot must still identify the exact native descriptor.
    const auto nativeTargets = ctrl->GetPipelineState().GetOutputTargets();
    for (const auto& target : result.renderTargets) {
        ASSERT_LT(target.slot, nativeTargets.size());
        EXPECT_EQ(target.id, core::toResourceId(nativeTargets[target.slot].resource));
        EXPECT_EQ(target.firstMip, nativeTargets[target.slot].firstMip);
        EXPECT_EQ(target.firstSlice, nativeTargets[target.slot].firstSlice);
    }
}

TEST_F(PipelineEvidenceTest, BoundResourcesMatchNativeUsedDescriptors) {
    const auto bindings = core::getBindings(session);
    auto* ctrl = session.controller();
    const auto& native = ctrl->GetPipelineState();
    const auto used = native.GetAllUsedDescriptors(true);
    size_t verified = 0;
    for (const auto& u : used) {
        core::ShaderStage stage;
        switch (u.access.stage) {
            case ::ShaderStage::Vertex: stage = core::ShaderStage::Vertex; break;
            case ::ShaderStage::Hull: stage = core::ShaderStage::Hull; break;
            case ::ShaderStage::Domain: stage = core::ShaderStage::Domain; break;
            case ::ShaderStage::Geometry: stage = core::ShaderStage::Geometry; break;
            case ::ShaderStage::Pixel: stage = core::ShaderStage::Pixel; break;
            case ::ShaderStage::Compute: stage = core::ShaderStage::Compute; break;
            default: continue;
        }
        auto b = bindings.find(stage); ASSERT_NE(b, bindings.end());
        const std::vector<core::ShaderBindingDetail>* entries = nullptr;
        switch (CategoryForDescriptorType(u.access.type)) {
            case DescriptorCategory::ConstantBlock: entries = &b->second.constantBuffers; break;
            case DescriptorCategory::ReadOnlyResource: entries = &b->second.readOnlyResources; break;
            case DescriptorCategory::ReadWriteResource: entries = &b->second.readWriteResources; break;
            case DescriptorCategory::Sampler: entries = &b->second.samplers; break;
            default: continue;
        }
        const core::ShaderBindingDetail* found = nullptr;
        for (const auto& entry : *entries) {
            if (entry.descriptor && entry.arrayElement == u.access.arrayElement &&
                entry.descriptor->descriptorStore == core::toResourceId(u.access.descriptorStore) &&
                entry.descriptor->descriptorByteOffset == u.access.byteOffset) { found = &entry; break; }
        }
        ASSERT_NE(found, nullptr);
        const auto& d = *found->descriptor;
        EXPECT_EQ(d.resourceId, core::toResourceId(u.access.type == DescriptorType::Sampler ? u.sampler.object : u.descriptor.resource));
        EXPECT_EQ(d.byteSize, u.descriptor.byteSize);
        EXPECT_EQ(d.byteOffset, u.descriptor.byteOffset + d.dynamicByteOffset);
        EXPECT_FALSE(d.staticallyUnused);
        EXPECT_EQ(d.firstMip, u.descriptor.firstMip); EXPECT_EQ(d.firstSlice, u.descriptor.firstSlice);
        if (u.access.type == DescriptorType::Sampler || u.access.type == DescriptorType::ImageSampler) {
            ASSERT_TRUE(d.sampler);
            EXPECT_EQ(d.sampler->maxAnisotropy, u.sampler.maxAnisotropy);
            EXPECT_EQ(d.sampler->addressU, ToStr(u.sampler.addressU).c_str());
        }
        // Cross-check dynamic constant offsets against RenderDoc's separate
        // helper, which applies offsets internally (the all-used helper does not).
        if (CategoryForDescriptorType(u.access.type) == DescriptorCategory::ConstantBlock &&
            u.access.index != DescriptorAccess::NoShaderBinding)
            EXPECT_EQ(d.byteOffset, native.GetConstantBlock(u.access.stage, u.access.index, u.access.arrayElement).descriptor.byteOffset);
        ++verified;
    }
    EXPECT_GT(verified, 0u) << "Fixture must contain real descriptor evidence";
}

TEST_F(PipelineEvidenceTest, ExplicitQueriesAndFailuresPreserveSessionCursor) {
    const auto original = session.currentEventId();
    const auto baseline = mcp::to_json(core::getPipelineState(session));
    const auto originalAccess = session.controller()->GetDescriptorAccess();
    const auto requested = draws.back().eventId;
    const auto inspected = core::getPipelineState(session, requested);
    EXPECT_EQ(inspected.eventId, requested);
    EXPECT_EQ(session.currentEventId(), original);
    EXPECT_EQ(session.controller()->GetDescriptorAccess(), originalAccess);
    core::getBindings(session, requested);
    EXPECT_EQ(session.currentEventId(), original);
    EXPECT_EQ(session.controller()->GetDescriptorAccess(), originalAccess);
    EXPECT_THROW(core::getPipelineState(session, (std::numeric_limits<uint32_t>::max)()), core::CoreError);
    EXPECT_THROW(core::getBindings(session, (std::numeric_limits<uint32_t>::max)()), core::CoreError);
    EXPECT_EQ(session.currentEventId(), original);
    EXPECT_EQ(mcp::to_json(core::getPipelineState(session)), baseline);
}

// Independent replay oracle: select the actual pass draw directly, then inspect
// native output descriptors and texture metadata without using getPipelineState.
struct NativePassAttachments {
    std::vector<::ResourceId> colors;
    ::ResourceId depth;
    uint32_t width = 0, height = 0;
};

NativePassAttachments sampleNativePass(IReplayController* ctrl, uint32_t eventId) {
    ctrl->SetFrameEvent(eventId, true);
    const auto& pipe = ctrl->GetPipelineState();
    const auto targets = pipe.GetOutputTargets();
    size_t colorCount = targets.size();
    // Generic Vulkan outputs append resolves after the color slots.
    if (ctrl->GetAPIProperties().pipelineType == GraphicsAPI::Vulkan)
        colorCount = ctrl->GetVulkanPipelineState()->currentPass.renderpass.colorAttachments.size();
    NativePassAttachments expected;
    for (size_t i = 0; i < colorCount && i < targets.size(); ++i)
        if (targets[i].resource != ::ResourceId::Null()) expected.colors.push_back(targets[i].resource);
    expected.depth = pipe.GetDepthTarget().resource;
    if (!expected.colors.empty()) {
        for (const auto& texture : ctrl->GetTextures()) {
            if (texture.resourceId == expected.colors.front()) {
                expected.width = texture.width;
                expected.height = texture.height;
                break;
            }
        }
    }
    return expected;
}

TEST_F(PipelineEvidenceTest, PassAttachmentsUsePassDrawAndRestoreFreshCursor) {
    // Reopen the shared fixture to obtain the initial cursor without keeping
    // simultaneous replay controllers alive on drivers that cannot isolate them.
    const auto capturePath = session.capturePath();
    session.close();
    session.open(capturePath);
    auto& fresh = session;
    ASSERT_EQ(fresh.currentEventId(), 0u);
    auto* ctrl = fresh.controller();
    const auto ranges = core::enumeratePassRanges(fresh);
    ASSERT_FALSE(ranges.empty());
    const core::PassRange* selected = nullptr;
    NativePassAttachments expected;
    for (const auto& range : ranges) {
        if (!range.firstDrawEventId) continue;
        expected = sampleNativePass(ctrl, range.firstDrawEventId);
        if (!expected.colors.empty()) { selected = &range; break; }
    }
    ASSERT_NE(selected, nullptr) << "Fixture must contain a pass with a real color attachment";
    ASSERT_GT(expected.width, 0u);
    ctrl->SetFrameEvent(0, true);
    const auto originalAccess = ctrl->GetDescriptorAccess();
    const auto originalTargets = ctrl->GetPipelineState().GetOutputTargets();
    // The pre-fix implementation selected a native draw, then called a query
    // without eventId; QueryEvent consequently tried the Session cursor (0).
    const auto attachments = core::getPassAttachments(fresh, selected->beginEventId);
    EXPECT_EQ(attachments.eventId, selected->beginEventId);
    ASSERT_EQ(attachments.colorTargets.size(), expected.colors.size());
    for (size_t i = 0; i < expected.colors.size(); ++i)
        EXPECT_EQ(attachments.colorTargets[i].resourceId, core::toResourceId(expected.colors[i]));
    EXPECT_EQ(attachments.colorTargets.front().width, expected.width);
    EXPECT_EQ(attachments.colorTargets.front().height, expected.height);
    EXPECT_EQ(attachments.hasDepth, expected.depth != ::ResourceId::Null());
    if (attachments.hasDepth) EXPECT_EQ(attachments.depthTarget.resourceId, core::toResourceId(expected.depth));
    EXPECT_EQ(fresh.currentEventId(), 0u);
    EXPECT_EQ(ctrl->GetDescriptorAccess(), originalAccess);
    EXPECT_EQ(ctrl->GetPipelineState().GetOutputTargets(), originalTargets);
}

TEST_F(PipelineEvidenceTest, PassStatisticsUseEachPassDrawAndRestoreFreshCursor) {
    // Reopen the shared fixture to obtain the initial cursor without keeping
    // simultaneous replay controllers alive on drivers that cannot isolate them.
    const auto capturePath = session.capturePath();
    session.close();
    session.open(capturePath);
    auto& fresh = session;
    ASSERT_EQ(fresh.currentEventId(), 0u);
    auto* ctrl = fresh.controller();
    const auto ranges = core::enumeratePassRanges(fresh);
    ASSERT_FALSE(ranges.empty());
    std::vector<NativePassAttachments> expected;
    size_t realAttachments = 0;
    for (const auto& range : ranges) {
        auto native = range.firstDrawEventId ? sampleNativePass(ctrl, range.firstDrawEventId) : NativePassAttachments{};
        realAttachments += native.colors.size();
        expected.push_back(std::move(native));
    }
    ASSERT_GT(realAttachments, 0u) << "Fixture must exercise actual render targets";
    ctrl->SetFrameEvent(0, true);
    const auto originalAccess = ctrl->GetDescriptorAccess();
    const auto originalTargets = ctrl->GetPipelineState().GetOutputTargets();
    const auto statistics = core::getPassStatistics(fresh);
    ASSERT_EQ(statistics.size(), ranges.size());
    for (size_t i = 0; i < ranges.size(); ++i) {
        SCOPED_TRACE(ranges[i].name);
        EXPECT_EQ(statistics[i].eventId, ranges[i].beginEventId);
        EXPECT_EQ(statistics[i].rtWidth, expected[i].width);
        EXPECT_EQ(statistics[i].rtHeight, expected[i].height);
        EXPECT_EQ(statistics[i].attachmentCount,
                  expected[i].colors.size() + (expected[i].depth != ::ResourceId::Null() ? 1u : 0u));
    }
    EXPECT_EQ(fresh.currentEventId(), 0u);
    EXPECT_EQ(ctrl->GetDescriptorAccess(), originalAccess);
    EXPECT_EQ(ctrl->GetPipelineState().GetOutputTargets(), originalTargets);
}

TEST(PipelineEvidenceValidation, InvalidEventValuesCannotWrapIntoValidEvents) {
    core::Session session;
    core::DiffSession diff;
    mcp::ToolRegistry registry;
    mcp::tools::registerPipelineTools(registry);
    mcp::ToolContext context{session, diff};
    for (const auto& name : {"get_pipeline_state", "get_bindings"}) {
        for (const auto& invalid : {nlohmann::json(-1), nlohmann::json(0), nlohmann::json(1.5),
                                  nlohmann::json(4294967297ULL), nlohmann::json("1")}) {
            EXPECT_THROW(registry.callTool(name, context, {{"eventId", invalid}}),
                         mcp::InvalidParamsError) << "Accepted invalid eventId " << invalid;
        }
    }
}
} // namespace
