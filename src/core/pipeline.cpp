#include "core/pipeline.h"
#include "core/errors.h"
#include "core/resource_id.h"
#include "core/session.h"

#include <renderdoc_replay.h>
// These API-agnostic helpers are supplied as source by RenderDoc, not DLL exports.
#include <pipestate.inl>

#include <algorithm>
#include <array>
#include <utility>

namespace renderdoc::core {
namespace {

constexpr std::array<std::pair<ShaderStage, ::ShaderStage>, 6> stages = {{
    {ShaderStage::Vertex, ::ShaderStage::Vertex}, {ShaderStage::Hull, ::ShaderStage::Hull},
    {ShaderStage::Domain, ::ShaderStage::Domain}, {ShaderStage::Geometry, ::ShaderStage::Geometry},
    {ShaderStage::Pixel, ::ShaderStage::Pixel}, {ShaderStage::Compute, ::ShaderStage::Compute}
}};

bool hasEvent(const rdcarray<ActionDescription>& actions, uint32_t eventId) {
    for (const auto& action : actions) {
        if (action.eventId == eventId) return true;
        for (const auto& event : action.events)
            if (event.eventId == eventId) return true;
        if (hasEvent(action.children, eventId)) return true;
    }
    return false;
}

// Queries leave the controller and Session cursor in agreement, including on
// exceptions. Always select the Session event first: older core queries can
// have moved the controller without updating Session::currentEventId().
class QueryEvent {
public:
    QueryEvent(const Session& session, std::optional<uint32_t> requested)
        : ctrl(session.controller()), original(session.currentEventId()),
          eventId(requested.value_or(original)) {
        if (requested && (*requested == 0 || !hasEvent(ctrl->GetRootActions(), *requested)))
            throw CoreError(CoreError::Code::InvalidEventId,
                            "Event ID " + std::to_string(*requested) + " not found.");
        ctrl->SetFrameEvent(eventId, true);
    }
    ~QueryEvent() {
        if (eventId != original) ctrl->SetFrameEvent(original, true);
    }
    IReplayController* ctrl;
    uint32_t original, eventId;
};

StencilFaceState stencilFace(const ::StencilFace& f) {
    return {ToStr(f.failOperation).c_str(), ToStr(f.depthFailOperation).c_str(),
            ToStr(f.passOperation).c_str(), ToStr(f.function).c_str(),
            f.reference, f.compareMask, f.writeMask};
}

template <typename T> RasterizerState commonRasterizer(const T& r) {
    RasterizerState out;
    out.fillMode = ToStr(r.fillMode).c_str();
    out.cullMode = ToStr(r.cullMode).c_str();
    out.frontCCW = r.frontCCW;
    out.depthBias = r.depthBias;
    out.slopeScaledDepthBias = r.slopeScaledDepthBias;
    return out;
}

template <typename T> DepthStencilState commonDepthStencil(const T& d) {
    DepthStencilState out;
    out.depthEnable = d.depthEnable;
    out.depthWrites = d.depthWrites;
    out.depthFunction = ToStr(d.depthFunction).c_str();
    out.stencilEnable = d.stencilEnable;
    out.frontFace = stencilFace(d.frontFace);
    out.backFace = stencilFace(d.backFace);
    return out;
}

template <typename T> BlendState commonBlend(const T& b) {
    BlendState out;
    for (size_t i = 0; i < 4; ++i) out.blendFactor[i] = b.blendFactor[i];
    for (size_t i = 0; i < b.blends.size(); ++i) {
        const auto& t = b.blends[i];
        BlendTargetState target;
        target.slot = static_cast<uint32_t>(i);
        target.enabled = t.enabled;
        target.logicOperationEnabled = t.logicOperationEnabled;
        target.logicOperation = ToStr(t.logicOperation).c_str();
        target.writeMask = t.writeMask;
        target.colorBlend = {ToStr(t.colorBlend.source).c_str(),
            ToStr(t.colorBlend.destination).c_str(), ToStr(t.colorBlend.operation).c_str()};
        target.alphaBlend = {ToStr(t.alphaBlend.source).c_str(),
            ToStr(t.alphaBlend.destination).c_str(), ToStr(t.alphaBlend.operation).c_str()};
        out.targets.push_back(std::move(target));
    }
    return out;
}

// When independent blending is disabled D3D applies slot zero to every RT.
// Report effective per-slot state rather than inactive values in the PSO.
void applyIndependentBlend(BlendState& b, bool independent) {
    b.independentBlend = independent;
    if (!independent && !b.targets.empty()) {
        for (size_t i = 1; i < b.targets.size(); ++i) {
            b.targets[i] = b.targets[0];
            b.targets[i].slot = static_cast<uint32_t>(i);
        }
    }
}

void addViewport(PipelineState& state, const ::Viewport& v, uint32_t slot) {
    state.viewports.push_back({v.x, v.y, v.width, v.height, v.minDepth, v.maxDepth, slot, v.enabled});
}
void addScissor(PipelineState& state, const ::Scissor& s, uint32_t slot) {
    state.scissors.push_back({slot, s.x, s.y, s.width, s.height, s.enabled});
}
template <typename T> void addViewportScissors(PipelineState& state, const T& r) {
    for (size_t i = 0; i < r.viewports.size(); ++i)
        addViewport(state, r.viewports[i], static_cast<uint32_t>(i));
    for (size_t i = 0; i < r.scissors.size(); ++i)
        addScissor(state, r.scissors[i], static_cast<uint32_t>(i));
}

std::vector<ShaderBindingDetail>* categoryBindings(StageBindings& out, DescriptorCategory category) {
    switch (category) {
        case DescriptorCategory::ConstantBlock: return &out.constantBuffers;
        case DescriptorCategory::ReadOnlyResource: return &out.readOnlyResources;
        case DescriptorCategory::ReadWriteResource: return &out.readWriteResources;
        case DescriptorCategory::Sampler: return &out.samplers;
        default: return nullptr;
    }
}

template <typename T>
void addDeclarations(std::vector<ShaderBindingDetail>& out, const T& declarations, bool gl) {
    for (size_t i = 0; i < declarations.size(); ++i) {
        const auto& item = declarations[i];
        ShaderBindingDetail d;
        d.name = item.name.c_str();
        d.bindPoint = item.fixedBindNumber;
        d.bindPointKnown = !gl; // GL reflection has no physical binding location.
        if (!gl) d.bindSet = item.fixedBindSetOrSpace;
        d.arraySize = item.bindArraySize;
        d.reflectionIndex = static_cast<uint32_t>(i);
        out.push_back(std::move(d));
    }
}

SamplerBindingInfo samplerInfo(const SamplerDescriptor& s) {
    SamplerBindingInfo out;
    out.resourceId = toResourceId(s.object);
    out.addressU = ToStr(s.addressU).c_str(); out.addressV = ToStr(s.addressV).c_str();
    out.addressW = ToStr(s.addressW).c_str(); out.compareFunction = ToStr(s.compareFunction).c_str();
    out.minFilter = ToStr(s.filter.minify).c_str(); out.magFilter = ToStr(s.filter.magnify).c_str();
    out.mipFilter = ToStr(s.filter.mip).c_str(); out.filterFunction = ToStr(s.filter.filter).c_str();
    out.maxAnisotropy = s.maxAnisotropy; out.minLOD = s.minLOD;
    out.maxLOD = s.maxLOD; out.mipBias = s.mipBias;
    out.borderColorType = ToStr(s.borderColorType).c_str();
    for (size_t i = 0; i < 4; ++i) {
        if (s.borderColorType == CompType::UInt) out.borderColor[i] = s.borderColorValue.uintValue[i];
        else if (s.borderColorType == CompType::SInt) out.borderColor[i] = s.borderColorValue.intValue[i];
        else out.borderColor[i] = s.borderColorValue.floatValue[i];
    }
    out.srgbBorder = s.srgbBorder; out.seamlessCubemaps = s.seamlessCubemaps;
    out.unnormalized = s.unnormalized; out.creationTimeConstant = s.creationTimeConstant;
    return out;
}

DescriptorBindingInfo descriptorInfo(const UsedDescriptor& used, const VKPipe::State* vk) {
    const auto& d = used.descriptor;
    const auto& a = used.access;
    DescriptorBindingInfo out;
    out.resourceId = toResourceId(d.resource); out.viewId = toResourceId(d.view);
    out.secondaryResourceId = toResourceId(d.secondary);
    out.descriptorStore = toResourceId(a.descriptorStore);
    out.descriptorByteOffset = a.byteOffset; out.descriptorByteSize = a.byteSize;
    out.type = ToStr(a.type).c_str(); out.format = d.format.Name().c_str();
    out.textureType = ToStr(d.textureType).c_str(); out.flags = static_cast<uint32_t>(d.flags);
    out.byteOffset = d.byteOffset; out.byteSize = d.byteSize;
    // Unlike GetConstantBlock/GetReadOnlyResources, GetAllUsedDescriptors in
    // RenderDoc 1.44 returns raw descriptor offsets. Add each matching dynamic
    // offset exactly once using the native set/store and descriptor location.
    if (vk) {
        const auto& sets = a.stage == ::ShaderStage::Compute
            ? vk->compute.descriptorSets : vk->graphics.descriptorSets;
        for (const auto& set : sets) {
            if (set.descriptorSetResourceId != a.descriptorStore) continue;
            for (const auto& offset : set.dynamicOffsets) {
                if (offset.descriptorByteOffset == a.byteOffset)
                    out.dynamicByteOffset += offset.dynamicBufferByteOffset;
            }
        }
        out.byteOffset += out.dynamicByteOffset;
    }
    out.elementByteSize = d.elementByteSize; out.counterByteOffset = d.counterByteOffset;
    out.bufferStructCount = d.bufferStructCount; out.firstMip = d.firstMip; out.numMips = d.numMips;
    out.firstSlice = d.firstSlice; out.numSlices = d.numSlices; out.minLODClamp = d.minLODClamp;
    out.swizzle = {ToStr(d.swizzle.red).c_str(), ToStr(d.swizzle.green).c_str(),
                   ToStr(d.swizzle.blue).c_str(), ToStr(d.swizzle.alpha).c_str()};
    out.staticallyUnused = a.staticallyUnused;
    if (a.type == DescriptorType::Sampler || a.type == DescriptorType::ImageSampler)
        out.sampler = samplerInfo(used.sampler);
    if (a.type == DescriptorType::Sampler) out.resourceId = toResourceId(used.sampler.object);
    return out;
}

} // namespace

PipelineState getPipelineState(const Session& session, std::optional<uint32_t> eventId) {
    QueryEvent query(session, eventId);
    auto* ctrl = query.ctrl;
    PipelineState state;
    state.eventId = query.eventId;
    const auto api = ctrl->GetAPIProperties().pipelineType;
    const auto& pipe = ctrl->GetPipelineState();
    if (pipe.IsCaptureLoaded()) {
        const auto topology = pipe.GetPrimitiveTopology();
        if (topology != Topology::Unknown) state.topology = ToStr(topology).c_str();
        for (const auto& [stage, native] : stages) {
            const auto id = pipe.GetShader(native);
            if (id != ::ResourceId::Null())
                state.shaders.push_back({stage, toResourceId(id), pipe.GetShaderEntryPoint(native).c_str()});
        }
    }
    const auto textures = ctrl->GetTextures();
    const auto resources = ctrl->GetResources();
    auto targetInfo = [&](const Descriptor& descriptor, uint32_t slot,
                          std::optional<uint32_t> attachment = std::nullopt) {
        RenderTargetInfo rt;
        rt.id = toResourceId(descriptor.resource); rt.slot = slot; rt.attachmentIndex = attachment;
        rt.viewId = toResourceId(descriptor.view); rt.format = descriptor.format.Name().c_str();
        rt.firstMip = descriptor.firstMip; rt.numMips = descriptor.numMips;
        rt.firstSlice = descriptor.firstSlice; rt.numSlices = descriptor.numSlices;
        for (const auto& texture : textures) {
            if (texture.resourceId != descriptor.resource) continue;
            rt.width = texture.width; rt.height = texture.height;
            if (descriptor.format == ResourceFormat()) rt.format = texture.format.Name().c_str();
            break;
        }
        for (const auto& resource : resources)
            if (resource.resourceId == descriptor.resource) { rt.name = resource.name.c_str(); break; }
        return rt;
    };
    auto addTarget = [&](const Descriptor& d, uint32_t slot,
                         std::optional<uint32_t> attachment = std::nullopt) {
        if (d.resource != ::ResourceId::Null()) state.renderTargets.push_back(targetInfo(d, slot, attachment));
    };
    auto addDepth = [&](const Descriptor& d, std::optional<uint32_t> attachment = std::nullopt) {
        if (d.resource != ::ResourceId::Null()) state.depthTarget = targetInfo(d, 0, attachment);
    };

    switch (api) {
        case GraphicsAPI::D3D11: {
            state.api = GraphicsApi::D3D11;
            const auto* p = ctrl->GetD3D11PipelineState(); if (!p) break;
            auto r = commonRasterizer(p->rasterizer.state);
            const auto& n = p->rasterizer.state;
            r.depthBiasClamp = n.depthBiasClamp; r.depthClip = n.depthClip;
            r.scissorEnable = n.scissorEnable; r.multisampleEnable = n.multisampleEnable;
            r.antialiasedLines = n.antialiasedLines; r.forcedSampleCount = n.forcedSampleCount;
            r.conservativeRasterization = ToStr(n.conservativeRasterization).c_str(); state.rasterizer = r;
            auto d = commonDepthStencil(p->outputMerger.depthStencilState);
            d.depthReadOnly = p->outputMerger.depthReadOnly; d.stencilReadOnly = p->outputMerger.stencilReadOnly;
            state.depthStencil = d;
            auto b = commonBlend(p->outputMerger.blendState);
            b.alphaToCoverage = p->outputMerger.blendState.alphaToCoverage;
            b.sampleMask = p->outputMerger.blendState.sampleMask;
            applyIndependentBlend(b, p->outputMerger.blendState.independentBlend); state.blend = b;
            addViewportScissors(state, p->rasterizer);
            for (size_t i = 0; i < p->outputMerger.renderTargets.size(); ++i)
                addTarget(p->outputMerger.renderTargets[i], static_cast<uint32_t>(i));
            addDepth(p->outputMerger.depthTarget); break;
        }
        case GraphicsAPI::D3D12: {
            state.api = GraphicsApi::D3D12;
            const auto* p = ctrl->GetD3D12PipelineState(); if (!p) break;
            auto r = commonRasterizer(p->rasterizer.state);
            const auto& n = p->rasterizer.state;
            r.depthBiasClamp = n.depthBiasClamp; r.depthClip = n.depthClip;
            r.forcedSampleCount = n.forcedSampleCount;
            r.conservativeRasterization = ToStr(n.conservativeRasterization).c_str(); state.rasterizer = r;
            auto d = commonDepthStencil(p->outputMerger.depthStencilState);
            const auto& nd = p->outputMerger.depthStencilState;
            d.depthBoundsEnable = nd.depthBoundsEnable; d.minDepthBounds = nd.minDepthBounds;
            d.maxDepthBounds = nd.maxDepthBounds; d.depthReadOnly = p->outputMerger.depthReadOnly;
            d.stencilReadOnly = p->outputMerger.stencilReadOnly; state.depthStencil = d;
            auto b = commonBlend(p->outputMerger.blendState);
            b.alphaToCoverage = p->outputMerger.blendState.alphaToCoverage;
            b.sampleMask = p->rasterizer.sampleMask;
            applyIndependentBlend(b, p->outputMerger.blendState.independentBlend); state.blend = b;
            addViewportScissors(state, p->rasterizer);
            for (size_t i = 0; i < p->outputMerger.renderTargets.size(); ++i)
                addTarget(p->outputMerger.renderTargets[i], static_cast<uint32_t>(i));
            addDepth(p->outputMerger.depthTarget); break;
        }
        case GraphicsAPI::OpenGL: {
            state.api = GraphicsApi::OpenGL;
            const auto* p = ctrl->GetGLPipelineState(); if (!p) break;
            auto r = commonRasterizer(p->rasterizer.state);
            const auto& n = p->rasterizer.state;
            r.depthBiasClamp = n.offsetClamp; r.depthClamp = n.depthClamp;
            r.multisampleEnable = n.multisampleEnable; r.lineWidth = n.lineWidth;
            r.rasterizerDiscard = p->vertexProcessing.discard; state.rasterizer = r;
            DepthStencilState d;
            d.depthEnable = p->depthState.depthEnable; d.depthWrites = p->depthState.depthWrites;
            d.depthFunction = ToStr(p->depthState.depthFunction).c_str();
            d.depthBoundsEnable = p->depthState.depthBounds; d.minDepthBounds = p->depthState.nearBound;
            d.maxDepthBounds = p->depthState.farBound; d.stencilEnable = p->stencilState.stencilEnable;
            d.frontFace = stencilFace(p->stencilState.frontFace); d.backFace = stencilFace(p->stencilState.backFace);
            state.depthStencil = d;
            auto b = commonBlend(p->framebuffer.blendState);
            b.alphaToCoverage = n.alphaToCoverage; b.alphaToOne = n.alphaToOne;
            b.sampleMask = n.sampleMaskValue; b.sampleMaskEnabled = n.sampleMask; state.blend = b;
            addViewportScissors(state, p->rasterizer);
            const auto& fbo = p->framebuffer.drawFBO;
            for (size_t i = 0; i < fbo.drawBuffers.size(); ++i) {
                const auto index = fbo.drawBuffers[i];
                if (index >= 0 && static_cast<size_t>(index) < fbo.colorAttachments.size())
                    addTarget(fbo.colorAttachments[index], static_cast<uint32_t>(i), static_cast<uint32_t>(index));
            }
            addDepth(fbo.depthAttachment); break;
        }
        case GraphicsAPI::Vulkan: {
            state.api = GraphicsApi::Vulkan;
            const auto* p = ctrl->GetVulkanPipelineState(); if (!p) break;
            auto r = commonRasterizer(p->rasterizer);
            const auto& n = p->rasterizer;
            r.depthBiasClamp = n.depthBiasClamp; r.depthClamp = n.depthClampEnable;
            r.depthClip = n.depthClipEnable; r.depthBiasEnable = n.depthBiasEnable;
            r.rasterizerDiscard = n.rasterizerDiscardEnable; r.lineWidth = n.lineWidth;
            r.conservativeRasterization = ToStr(n.conservativeRasterization).c_str(); state.rasterizer = r;
            const auto& nd = p->depthStencil;
            DepthStencilState d;
            d.depthEnable = nd.depthTestEnable; d.depthWrites = nd.depthWriteEnable;
            d.depthFunction = ToStr(nd.depthFunction).c_str(); d.stencilEnable = nd.stencilTestEnable;
            d.depthBoundsEnable = nd.depthBoundsEnable; d.minDepthBounds = nd.minDepthBounds;
            d.maxDepthBounds = nd.maxDepthBounds; d.frontFace = stencilFace(nd.frontFace);
            d.backFace = stencilFace(nd.backFace); state.depthStencil = d;
            auto b = commonBlend(p->colorBlend);
            b.alphaToCoverage = p->colorBlend.alphaToCoverageEnable; b.alphaToOne = p->colorBlend.alphaToOneEnable;
            b.sampleMask = p->multisample.sampleMask; state.blend = b;
            for (size_t i = 0; i < p->viewportScissor.viewportScissors.size(); ++i) {
                const auto& vs = p->viewportScissor.viewportScissors[i];
                addViewport(state, vs.vp, static_cast<uint32_t>(i));
                addScissor(state, vs.scissor, static_cast<uint32_t>(i));
            }
            const auto& rp = p->currentPass.renderpass; const auto& fb = p->currentPass.framebuffer;
            for (size_t i = 0; i < rp.colorAttachments.size(); ++i) {
                const auto index = rp.colorAttachments[i];
                if (index < fb.attachments.size()) addTarget(fb.attachments[index], static_cast<uint32_t>(i), index);
            }
            if (rp.depthstencilAttachment >= 0 && static_cast<size_t>(rp.depthstencilAttachment) < fb.attachments.size())
                addDepth(fb.attachments[rp.depthstencilAttachment], static_cast<uint32_t>(rp.depthstencilAttachment));
            break;
        }
        default: break;
    }
    return state;
}

std::map<ShaderStage, StageBindings> getBindings(const Session& session, std::optional<uint32_t> eventId) {
    QueryEvent query(session, eventId);
    auto* ctrl = query.ctrl;
    const auto api = ctrl->GetAPIProperties().pipelineType;
    const auto& pipe = ctrl->GetPipelineState();
    const auto* vk = api == GraphicsAPI::Vulkan ? ctrl->GetVulkanPipelineState() : nullptr;
    std::map<ShaderStage, StageBindings> result;
    for (const auto& [stage, native] : stages) {
        const auto id = pipe.GetShader(native);
        const auto* refl = pipe.GetShaderReflection(native);
        if (id == ::ResourceId::Null() && !refl) continue;
        auto& b = result[stage]; b.shaderId = toResourceId(id);
        if (!refl) continue;
        const bool gl = api == GraphicsAPI::OpenGL;
        addDeclarations(b.constantBuffers, refl->constantBlocks, gl);
        addDeclarations(b.readOnlyResources, refl->readOnlyResources, gl);
        addDeclarations(b.readWriteResources, refl->readWriteResources, gl);
        addDeclarations(b.samplers, refl->samplers, gl);
        for (size_t i = 0; i < b.constantBuffers.size(); ++i) {
            b.constantBuffers[i].byteSize = refl->constantBlocks[i].byteSize;
            b.constantBuffers[i].variableCount = static_cast<uint32_t>(refl->constantBlocks[i].variables.size());
            b.constantBuffers[i].bufferBacked = refl->constantBlocks[i].bufferBacked;
        }
    }
    const auto used = pipe.GetAllUsedDescriptors(true);
    // Query logical locations per store in batches: GL bindings are dynamic,
    // and bindless descriptors may have no shader reflection index at all.
    std::map<ResourceId, std::vector<size_t>> byStore;
    for (size_t i = 0; i < used.size(); ++i)
        if (used[i].access.descriptorStore != ::ResourceId::Null())
            byStore[toResourceId(used[i].access.descriptorStore)].push_back(i);
    std::map<size_t, DescriptorLogicalLocation> locations;
    for (const auto& [store, indices] : byStore) {
        rdcarray<DescriptorRange> ranges;
        for (auto i : indices) ranges.push_back(DescriptorRange(used[i].access));
        const auto locs = ctrl->GetDescriptorLocations(used[indices[0]].access.descriptorStore, ranges);
        for (size_t j = 0; j < indices.size() && j < locs.size(); ++j) locations.emplace(indices[j], locs[j]);
    }
    for (size_t i = 0; i < used.size(); ++i) {
        const auto& u = used[i];
        auto stage = std::find_if(stages.begin(), stages.end(), [&](const auto& s) { return s.second == u.access.stage; });
        if (stage == stages.end()) continue;
        auto& b = result[stage->first];
        auto* list = categoryBindings(b, CategoryForDescriptorType(u.access.type));
        if (!list) continue;
        // Preserve declarations without descriptor evidence, replacing a matched
        // declaration with its first element and expanding additional array elements.
        auto existing = list->end();
        // Direct heap accesses have no declaration to match. Avoid scanning an
        // ever-growing list for every bindless access (quadratic in heap usage).
        if (u.access.index != DescriptorAccess::NoShaderBinding)
            existing = std::find_if(list->begin(), list->end(), [&](const auto& d) {
                return d.reflectionIndex && *d.reflectionIndex == u.access.index;
            });
        ShaderBindingDetail detail;
        detail.bindPointKnown = false;
        if (existing != list->end()) detail = *existing;
        detail.arrayElement = u.access.arrayElement;
        if (u.access.index != DescriptorAccess::NoShaderBinding) detail.reflectionIndex = u.access.index;
        auto location = locations.find(i);
        if (location != locations.end()) {
            detail.logicalBindName = location->second.logicalBindName.c_str();
            // Logical fixed numbers on explicit APIs may encode a heap offset
            // rather than a shader register/binding. Do not relabel those as
            // reflection bindings. Preserve their native logical name instead.
            if ((api == GraphicsAPI::OpenGL || api == GraphicsAPI::D3D11) &&
                location->second.category != DescriptorCategory::Unknown) {
                detail.bindPoint = location->second.fixedBindNumber;
                detail.bindPointKnown = true;
            }
        }
        detail.descriptor = descriptorInfo(u, vk);
        if (existing != list->end() && !existing->descriptor) *existing = std::move(detail);
        else list->push_back(std::move(detail));
    }
    return result;
}

} // namespace renderdoc::core
