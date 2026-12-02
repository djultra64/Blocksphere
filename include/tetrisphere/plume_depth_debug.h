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

#define PLUME_DEPTH_DEBUG_PIPELINE()                                                                         \
    if (plumeDepthDebug()) {                                                                                 \
        std::fprintf(stderr,                                                                                 \
            "plume_depth pipeline=%p format=%d enabled=%d func=%d write=%d clip=%d cull=%d dynbias=%d "      \
            "bias=%d slope=%g\n",                                                                            \
            (void *)state.renderPipelineState, int(desc.depthTargetFormat), int(desc.depthEnabled),          \
            int(desc.depthFunction), int(desc.depthWriteEnabled), int(desc.depthClipEnabled),               \
            int(desc.cullMode), int(desc.dynamicDepthBiasEnabled), int(desc.depthBias),                      \
            double(desc.slopeScaledDepthBias));                                                              \
    }

#define PLUME_DEPTH_DEBUG_ENCODER()                                                                          \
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

#define PLUME_DEPTH_DEBUG_DRAW()                                                                             \
    if (plumeDepthDebugLine()) {                                                                             \
        std::fprintf(stderr, "plume_depth draw pipeline=%p\n", (void *)activeRenderState->renderPipelineState); \
    }

// Experiment: PLUME_FORCE_DEPTH_CLIP makes every pipeline use depth clipping
// instead of depth clamping, to test whether depth clamp misbehaves on a GPU.
static bool plumeForceDepthClip() {
    static const bool enabled = std::getenv("PLUME_FORCE_DEPTH_CLIP") != nullptr;
    return enabled;
}
