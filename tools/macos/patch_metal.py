"""Build macOS copies of the locked plume and RT64 sources (OmskInfo, PR #2)."""
import argparse
from pathlib import Path
from textwrap import indent


def replace(source, old, new, count=1):
    if source.count(old) != count:
        raise ValueError(f"unexpected Metal source, expected {count} matches for {old!r}")
    return source.replace(old, new)


def patch_plume(source):
    # Tier 2 uses gpuResourceID, unavailable before macOS 13.
    source = replace(source, "useArgumentBuffersTier2 = mtl->argumentBuffersSupport()",
                     "useArgumentBuffersTier2 = osVersion.majorVersion >= 13 && mtl->argumentBuffersSupport()")

    # Big Sur can return immutable NSData from resolveCounterRange.
    source = replace(source,
        "std::memcpy(results.data(), data->mutableBytes(), results.size() * sizeof(uint64_t));",
        """std::fill(results.begin(), results.end(), 0);
        if (data != nullptr) {
            const auto bytes = reinterpret_cast<CFDataRef>(data);
            const auto size = std::min(size_t(CFDataGetLength(bytes)), results.size() * sizeof(uint64_t));
            if (size) std::memcpy(results.data(), CFDataGetBytePtr(bytes), size);
        }""")

    # Pipelines without bias otherwise inherit uninitialized values.
    source = replace(source, "if (desc.dynamicDepthBiasEnabled) {",
        """state.depthBiasConstantFactor = 0.0f;
        state.depthBiasClamp = 0.0f;
        state.depthBiasSlopeFactor = 0.0f;
        state.dynamicDepthBiasEnabled = false;
        if (desc.dynamicDepthBiasEnabled) {""")

    # Both partial clear paths bind their own pipeline. Invalidate the cached
    # bindings so the next draw restores depth testing and the viewport.
    for spaces in (8, 12):
        prefix = " " * spaces
        source = replace(source, "\n" + prefix + "stateCache = previousCache;",
            "\n" + indent("""stateCache = previousCache;
stateCache.lastPipelineState = nullptr;
stateCache.lastDepthStencilState = nullptr;
stateCache.lastCullMode = MTL::CullModeNone;
stateCache.lastDepthBias = 0.0f;
stateCache.lastDepthBiasClamp = 0.0f;
stateCache.lastSlopeScaledDepthBias = 0.0f;
stateCache.lastViewports.clear();
stateCache.lastScissors.clear();""", prefix))

    # Iris Plus may skip passes containing only load actions, leaving stale
    # pixels in the fullscreen bars. Also issue explicit full-extent draws.
    source = replace(source, """    void MetalCommandList::handlePendingClears() {
        if (!pendingClears.active) {
            return;
        }

        checkActiveRenderEncoder();
        endActiveRenderEncoder();""",
        """    void MetalCommandList::handlePendingClears() {
        if (!pendingClears.active) {
            return;
        }

        const auto saved = pendingClears;
        checkActiveRenderEncoder();
        const RenderRect full(0, 0, int32_t(targetFramebuffer->width), int32_t(targetFramebuffer->height));
        const auto colors = uint32_t(targetFramebuffer->colorAttachments.size());
        for (uint32_t i = 0; i < colors; ++i) {
            if (saved.initialAction[i] == MTL::LoadActionClear) {
                clearColor(i, saved.clearValues[i].color, &full, 1);
            }
        }
        const auto format = targetFramebuffer->depthAttachment.format;
        if (format != RenderFormat::UNKNOWN) {
            const bool depth = saved.initialAction[colors] == MTL::LoadActionClear;
            const bool stencil = RenderFormatIsStencil(format) &&
                saved.initialAction[colors + 1] == MTL::LoadActionClear;
            if (depth || stencil) {
                clearDepthStencil(depth, stencil, depth ? saved.clearValues[colors].depth : 0.0f,
                    stencil ? uint32_t(saved.clearValues[colors + 1].stencil) : 0, &full, 1);
            }
        }
        endActiveRenderEncoder();""")
    return "#include <CoreFoundation/CoreFoundation.h>\n#include <algorithm>\n" + source


def patch_raster(source):
    # Iris Plus drops depth writes when the second fragment output is unused.
    # It contains 1 for opaque draws, so dual-source blending preserves color.
    return replace(source, "if (c.alphaBlend) {",
                   "// Keep dual-source blending active for Metal depth writes.\n        {")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rt64", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    copies = {
        "contrib/plume/plume_metal.cpp": patch_plume,
        "render/rt64_raster_shader.cpp": patch_raster,
    }
    args.output.mkdir(parents=True, exist_ok=True)
    for name, patch in copies.items():
        original = args.rt64 / "src" / name
        patched = patch(original.read_text(encoding="utf-8")).encode()
        output = args.output / original.name
        if not output.exists() or output.read_bytes() != patched:
            output.write_bytes(patched)


if __name__ == "__main__":
    main()
