// Optional depth diagnostics for the patched macOS copy of plume_metal.cpp.
// Nothing is printed unless the PLUME_DEBUG_DEPTH environment variable is set.
#pragma once

#include <cstdio>
#include <cstdlib>

static bool plumeDepthDebug() {
    static const bool enabled = std::getenv("PLUME_DEBUG_DEPTH") != nullptr;
    return enabled;
}

static int plumeDepthDebugBudget = 3000;

static bool plumeDepthDebugLine() {
    if (!plumeDepthDebug() || plumeDepthDebugBudget <= 0) {
        return false;
    }
    --plumeDepthDebugBudget;
    return true;
}

#include <mutex>
#include <string>
#include <unordered_map>

static std::mutex plumeDepthPipelineMutex;
static std::unordered_map<const void *, int> plumeDepthPipelineFlags;
static thread_local int plumeDepthEncoderDraws = 0;
static thread_local int plumeDepthEncoderWriteDraws = 0;
// One letter per draw in the current pass: n = no depth, c = compare only,
// w = write only, b = compare and write (plus the comparison function digit
// after c/b). Capped to keep log lines short.
static thread_local std::string plumeDepthEncoderDrawKinds;

// Experiment: PLUME_DEPTH_ALWAYS makes depth-tested pipelines pass the depth
// test unconditionally (still writing depth), to see what depth draws produce.
// Experiment: PLUME_DEPTH_CLEAR_HALF clears depth to 0.5 instead of the
// requested value, so a readback can tell cleared pixels from written 1.0s.
static float plumeClearDepth(float requested) {
    static const bool half = std::getenv("PLUME_DEPTH_CLEAR_HALF") != nullptr;
    return half ? 0.5f : requested;
}

// Experiment: PLUME_SKIP_DEPTH_DRAWS skips every draw whose pipeline writes
// depth, to see which parts of the picture those draws produce.
static bool plumeSkipDepthDraws() {
    static const bool enabled = std::getenv("PLUME_SKIP_DEPTH_DRAWS") != nullptr;
    return enabled;
}

// Experiment: PLUME_FORCE_CLEAR_DSS binds plume's own "always pass, write
// depth" state (the one its depth clears use) right before every draw whose
// pipeline writes depth, bypassing the pipeline's depth-stencil state object.
static bool plumeForceClearDss() {
    static const bool enabled = std::getenv("PLUME_FORCE_CLEAR_DSS") != nullptr;
    return enabled;
}

static bool plumeDepthAlways() {
    static const bool enabled = std::getenv("PLUME_DEPTH_ALWAYS") != nullptr;
    return enabled;
}

static int plumeDepthFlagsFor(const void *pipeline) {
    std::lock_guard<std::mutex> lock(plumeDepthPipelineMutex);
    auto it = plumeDepthPipelineFlags.find(pipeline);
    return (it != plumeDepthPipelineFlags.end()) ? it->second : 0;
}

#define PLUME_DEPTH_DEBUG_PIPELINE()                                                                         \
    if (plumeDepthDebug()) {                                                                                 \
        {                                                                                                    \
            std::lock_guard<std::mutex> dbgLock(plumeDepthPipelineMutex);                                    \
            plumeDepthPipelineFlags[(const void *)state.renderPipelineState] =                               \
                (desc.depthEnabled ? 1 : 0) | (desc.depthWriteEnabled ? 2 : 0) |                              \
                ((desc.depthTargetFormat != RenderFormat::UNKNOWN) ? 4 : 0) | (int(desc.depthFunction) << 8); \
        }                                                                                                    \
        std::fprintf(stderr,                                                                                 \
            "plume_depth pipeline=%p format=%d enabled=%d func=%d write=%d clip=%d cull=%d dynbias=%d "      \
            "bias=%d slope=%g\n",                                                                            \
            (void *)state.renderPipelineState, int(desc.depthTargetFormat), int(desc.depthEnabled),          \
            int(desc.depthFunction), int(desc.depthWriteEnabled), int(desc.depthClipEnabled),               \
            int(desc.cullMode), int(desc.dynamicDepthBiasEnabled), int(desc.depthBias),                      \
            double(desc.slopeScaledDepthBias));                                                              \
    }

#define PLUME_DEPTH_DEBUG_ENCODER()                                                                          \
    plumeDepthEncoderDraws = 0;                                                                              \
    plumeDepthEncoderWriteDraws = 0;                                                                         \
    plumeDepthEncoderDrawKinds.clear();                                                                      \
    if (plumeDepthDebugLine()) {                                                                             \
        MTL::Texture *dbgColor = targetFramebuffer->colorAttachments.empty()                                 \
            ? nullptr : targetFramebuffer->colorAttachments[0].getTexture();                                 \
        MTL::Texture *dbgDepth = (targetFramebuffer->depthAttachment.format != RenderFormat::UNKNOWN)        \
            ? targetFramebuffer->depthAttachment.getTexture() : nullptr;                                     \
        std::fprintf(stderr, "plume_depth encoder color=%dx%d depth=%p %dx%d fmt=%d load=%d clear=%g\n",     \
            dbgColor ? int(dbgColor->width()) : 0, dbgColor ? int(dbgColor->height()) : 0,                   \
            (void *)dbgDepth, dbgDepth ? int(dbgDepth->width()) : 0, dbgDepth ? int(dbgDepth->height()) : 0, \
            dbgDepth ? int(dbgDepth->pixelFormat()) : 0,                                                     \
            dbgDepth ? int(renderDescriptor->depthAttachment()->loadAction()) : -1,                          \
            dbgDepth ? renderDescriptor->depthAttachment()->clearDepth() : 0.0);                             \
    }

#define PLUME_DEPTH_DEBUG_BIND()                                                                             \
    if (plumeDepthDebugLine()) {                                                                             \
        std::fprintf(stderr, "plume_depth bind pipeline=%p clipmode=%d\n",                                   \
            (void *)activeRenderState->renderPipelineState, int(activeRenderState->depthClipMode));          \
    }

#define PLUME_DEPTH_DEBUG_BIAS()                                                                             \
    if (plumeDepthDebugLine()) {                                                                             \
        std::fprintf(stderr, "plume_depth setbias bias=%g slope=%g clamp=%g\n",                              \
            double(newDepthBias), double(newSlopeScale), double(newClamp));                                  \
    }

#define PLUME_DEPTH_DEBUG_VIEWPORT()                                                                         \
    if (plumeDepthDebugLine()) {                                                                             \
        std::fprintf(stderr, "plume_depth viewport %gx%g znear=%g zfar=%g\n",                                \
            viewportVector[0].width, viewportVector[0].height, viewportVector[0].znear,                     \
            viewportVector[0].zfar);                                                                         \
    }

// Records a non-draw event in the current pass's draw list:
// Z = partial depth clear drawn as quads, C = partial colour clear.
#define PLUME_DEPTH_DEBUG_MARK(CH)                                                                           \
    if (plumeDepthDebug() && (plumeDepthEncoderDrawKinds.size() < 120)) {                                    \
        plumeDepthEncoderDrawKinds += (CH);                                                                  \
    }

#define PLUME_DEPTH_DEBUG_DRAW()                                                                             \
    if (plumeDepthDebug()) {                                                                                 \
        plumeDepthEncoderDraws++;                                                                            \
        const int dbgFlags = plumeDepthFlagsFor((const void *)activeRenderState->renderPipelineState);       \
        if ((dbgFlags & 6) == 6) { plumeDepthEncoderWriteDraws++; }                                          \
        if (plumeDepthEncoderDrawKinds.size() < 120) {                                                       \
            const bool dbgCmp = (dbgFlags & 5) == 5;                                                         \
            const bool dbgWrite = (dbgFlags & 6) == 6;                                                       \
            plumeDepthEncoderDrawKinds += dbgCmp ? (dbgWrite ? 'b' : 'c') : (dbgWrite ? 'w' : 'n');          \
            if (dbgCmp) { plumeDepthEncoderDrawKinds += char('0' + ((dbgFlags >> 8) & 0xF)); }               \
        }                                                                                                    \
    }                                                                                                        \
    if (plumeSkipDepthDraws() &&                                                                             \
        ((plumeDepthFlagsFor((const void *)activeRenderState->renderPipelineState) & 6) == 6)) {             \
        return;                                                                                              \
    }                                                                                                        \
    if (plumeForceClearDss() &&                                                                              \
        ((plumeDepthFlagsFor((const void *)activeRenderState->renderPipelineState) & 6) == 6)) {             \
        activeRenderEncoder->setDepthStencilState(device->clearDepthState);                                  \
        stateCache.lastDepthStencilState = nullptr;                                                          \
    }

// Experiment: PLUME_FORCE_DEPTH_CLIP makes every pipeline use depth clipping
// instead of depth clamping, to test whether depth clamp misbehaves on a GPU.
static bool plumeForceDepthClip() {
    static const bool enabled = std::getenv("PLUME_FORCE_DEPTH_CLIP") != nullptr;
    return enabled;
}

#include <algorithm>
#include <vector>

static int plumeDepthReadbackSeen = 0;
static int plumeDepthReadbackTaken = 0;

// After a render pass that used a full-size depth buffer, copy that buffer
// to CPU memory (every 40th such pass, 12 times at most) and report what it
// holds: how many pixels still have the clear value, and the range and number
// of distinct depth values that draws wrote.
#define PLUME_DEPTH_DEBUG_READBACK()                                                                         \
    if (plumeDepthDebug() && (targetFramebuffer != nullptr) &&                                               \
        (targetFramebuffer->depthAttachment.format == RenderFormat::D32_FLOAT) &&                            \
        (plumeDepthReadbackTaken < 12)) {                                                                    \
        MTL::Texture *dbgDepth = targetFramebuffer->depthAttachment.getTexture();                            \
        const int dbgDraws = plumeDepthEncoderDraws;                                                         \
        const int dbgWriteDraws = plumeDepthEncoderWriteDraws;                                               \
        const std::string dbgKinds = plumeDepthEncoderDrawKinds;                                             \
        if ((dbgDepth != nullptr) && (dbgDepth->sampleCount() == 1) && (dbgWriteDraws > 0) &&                \
            ((plumeDepthReadbackSeen++ % 4) == 3)) {                                                         \
            const int sampleIndex = plumeDepthReadbackTaken++;                                               \
            const NS::UInteger dbgWidth = dbgDepth->width();                                                 \
            const NS::UInteger dbgHeight = dbgDepth->height();                                               \
            MTL::Buffer *dbgBuffer = device->mtl->newBuffer(dbgWidth * dbgHeight * sizeof(float),            \
                MTL::ResourceStorageModeShared);                                                             \
            MTL::BlitCommandEncoder *dbgBlit = mtl->blitCommandEncoder();                                    \
            dbgBlit->copyFromTexture(dbgDepth, 0, 0, MTL::Origin(0, 0, 0), MTL::Size(dbgWidth, dbgHeight, 1), \
                dbgBuffer, 0, dbgWidth * sizeof(float), dbgWidth * dbgHeight * sizeof(float));              \
            dbgBlit->endEncoding();                                                                          \
            mtl->addCompletedHandler([dbgBuffer, dbgWidth, dbgHeight, sampleIndex, dbgDraws, dbgWriteDraws, dbgKinds](MTL::CommandBuffer *) { \
                const float *values = static_cast<const float *>(dbgBuffer->contents());                    \
                const size_t count = size_t(dbgWidth) * size_t(dbgHeight);                                   \
                std::vector<float> written;                                                                  \
                size_t ones = 0;                                                                             \
                size_t zeros = 0;                                                                            \
                size_t halves = 0;                                                                           \
                size_t nans = 0;                                                                             \
                for (size_t i = 0; i < count; i++) {                                                         \
                    if (values[i] != values[i]) { nans++; }                                                  \
                    else if (values[i] >= 1.0f) { ones++; }                                                  \
                    else if (values[i] == 0.5f) { halves++; }                                                \
                    else { if (values[i] <= 0.0f) { zeros++; } written.push_back(values[i]); }               \
                }                                                                                            \
                float minValue = 0.0f;                                                                       \
                float maxValue = 0.0f;                                                                       \
                size_t distinct = 0;                                                                         \
                if (!written.empty()) {                                                                      \
                    std::sort(written.begin(), written.end());                                               \
                    minValue = written.front();                                                              \
                    maxValue = written.back();                                                               \
                    distinct = size_t(std::unique(written.begin(), written.end()) - written.begin());        \
                }                                                                                            \
                std::fprintf(stderr, "plume_depth readback sample=%d draws=%d depthwritedraws=%d "           \
                    "size=%ux%u one=%zu half=%zu nan=%zu other=%zu "                                         \
                    "zero=%zu min=%.6f max=%.6f distinct=%zu center=%.6f kinds=%s\n", sampleIndex, dbgDraws, dbgWriteDraws, \
                    unsigned(dbgWidth), unsigned(dbgHeight), ones, halves, nans, written.size(), zeros, double(minValue), \
                    double(maxValue), distinct, double(values[(dbgHeight / 2) * dbgWidth + dbgWidth / 2]), dbgKinds.c_str()); \
                dbgBuffer->release();                                                                        \
            });                                                                                              \
        }                                                                                                    \
    }


// Experiment, off by default (One/Zero blending did not help in the depth
// probe; kept for comparison until a working fix replaces it): Intel Mac GPU drivers (seen on Iris Plus, macOS
// 11) store no depth from a draw whose fragment shader has a second colour
// output ([[color(0), index(1)]]) and a discard_fragment when the pipeline has
// blending disabled. RT64's 3D shaders all have both. Enabling blending with
// factors One and Zero gives the same colour and keeps the depth.
// PLUME_BLEND_ONE_ZERO turns it on.
static bool plumeBlendWorkaround() {
    static const bool enabled = std::getenv("PLUME_BLEND_ONE_ZERO") != nullptr;
    return enabled;
}

static bool plumeBlendablePixelFormat(MTL::PixelFormat format) {
    switch (format) {
    case MTL::PixelFormatR8Unorm:
    case MTL::PixelFormatRG8Unorm:
    case MTL::PixelFormatRGBA8Unorm:
    case MTL::PixelFormatRGBA8Unorm_sRGB:
    case MTL::PixelFormatBGRA8Unorm:
    case MTL::PixelFormatBGRA8Unorm_sRGB:
    case MTL::PixelFormatRGB10A2Unorm:
    case MTL::PixelFormatR16Unorm:
    case MTL::PixelFormatRG16Unorm:
    case MTL::PixelFormatRGBA16Unorm:
    case MTL::PixelFormatR16Float:
    case MTL::PixelFormatRG16Float:
    case MTL::PixelFormatRGBA16Float:
    case MTL::PixelFormatR32Float:
    case MTL::PixelFormatRG32Float:
    case MTL::PixelFormatRGBA32Float:
        return true;
    default:
        return false;
    }
}

#define PLUME_BLEND_WORKAROUND(attachment, blend, pipelineDesc)                                     \
    if (!(blend).blendEnabled && (pipelineDesc).depthWriteEnabled && plumeBlendWorkaround() &&       \
        plumeBlendablePixelFormat(attachment->pixelFormat())) {                                       \
        attachment->setBlendingEnabled(true);                                                         \
        attachment->setSourceRGBBlendFactor(MTL::BlendFactorOne);                                     \
        attachment->setDestinationRGBBlendFactor(MTL::BlendFactorZero);                               \
        attachment->setRgbBlendOperation(MTL::BlendOperationAdd);                                     \
        attachment->setSourceAlphaBlendFactor(MTL::BlendFactorOne);                                   \
        attachment->setDestinationAlphaBlendFactor(MTL::BlendFactorZero);                             \
        attachment->setAlphaBlendOperation(MTL::BlendOperationAdd);                                   \
    }

// Workaround, on by default: the Intel Mac driver (Iris Plus, macOS 11) seems
// to skip a render pass that only clears its attachments via the load action
// and draws nothing. plume issues such passes before barriers, so RT64's
// clear of the screen around a 16:9 picture was lost and showed stale memory
// in fullscreen. This also clears with a full-size quad inside that pass.
// PLUME_NO_EMPTY_CLEAR_WORKAROUND turns it off for comparison.
static bool plumeEmptyClearWorkaround() {
    static const bool enabled = std::getenv("PLUME_NO_EMPTY_CLEAR_WORKAROUND") == nullptr;
    return enabled;
}

#define PLUME_HANDLE_PENDING_CLEARS()                                                                 \
    const auto plumeSavedClears = pendingClears;                                                      \
    checkActiveRenderEncoder();                                                                       \
    if (plumeEmptyClearWorkaround()) {                                                                \
        const RenderRect plumeFull(0, 0, int32_t(targetFramebuffer->width),                           \
                                   int32_t(targetFramebuffer->height));                               \
        const uint32_t plumeColorCount = uint32_t(targetFramebuffer->colorAttachments.size());        \
        for (uint32_t plumeIndex = 0; plumeIndex < plumeColorCount; plumeIndex++) {                   \
            if (plumeSavedClears.initialAction[plumeIndex] == MTL::LoadActionClear) {                 \
                clearColor(plumeIndex, plumeSavedClears.clearValues[plumeIndex].color, &plumeFull, 1);\
            }                                                                                         \
        }                                                                                             \
        if (targetFramebuffer->depthAttachment.format != RenderFormat::UNKNOWN) {                     \
            const bool plumeDepth = plumeSavedClears.initialAction[plumeColorCount] == MTL::LoadActionClear; \
            const bool plumeStencil = RenderFormatIsStencil(targetFramebuffer->depthAttachment.format) && \
                plumeSavedClears.initialAction[plumeColorCount + 1] == MTL::LoadActionClear;          \
            if (plumeDepth || plumeStencil) {                                                         \
                clearDepthStencil(plumeDepth, plumeStencil,                                           \
                                  plumeSavedClears.clearValues[plumeColorCount].depth,                \
                                  uint32_t(plumeSavedClears.clearValues[plumeColorCount + 1].stencil),        \
                                  &plumeFull, 1);                                                     \
            }                                                                                         \
        }                                                                                             \
    }                                                                                                 \
    endActiveRenderEncoder();
