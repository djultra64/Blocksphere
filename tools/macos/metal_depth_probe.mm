// Standalone Metal depth-write probe for macOS.
//
// RT64's 3D draws record no depth on some Macs (seen on Intel Iris Plus,
// macOS 11) while RT64's depth-copy draw does. This program draws a quad at a
// known depth with depth writes enabled and reads the depth buffer back, once
// for each combination of the features those 3D draws use, to find the one
// that loses the depth. It needs no game files.
//
// Build and run:
//   clang++ -fobjc-arc -framework Metal -framework Foundation \
//       -framework CoreGraphics \
//       tools/macos/metal_depth_probe.mm -o .local/metal_depth_probe
//   .local/metal_depth_probe

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <cstdio>
#include <string>
#include <vector>

static NSString *const kShaderSource = @R"MSL(
#include <metal_stdlib>
using namespace metal;

struct VOut { float4 position [[position]]; };

struct Params { float depth; float w; float killX; float pad; };

vertex VOut probeVS(uint vid [[vertex_id]], constant Params &p [[buffer(0)]]) {
    const float2 corners[6] = { float2(-1, -1), float2(1, -1), float2(-1, 1),
                                float2(-1, 1), float2(1, -1), float2(1, 1) };
    VOut o;
    o.position = float4(corners[vid] * p.w, p.depth * p.w, p.w);
    return o;
}

struct OutSingle { float4 color [[color(0)]]; };
struct OutDual { float4 color [[color(0), index(0)]]; float4 blend [[color(0), index(1)]]; };

fragment OutSingle probeFS(VOut in [[stage_in]]) {
    OutSingle o; o.color = float4(1, 0, 0, 1); return o;
}

fragment OutSingle probeFSDiscard(VOut in [[stage_in]], constant Params &p [[buffer(0)]]) {
    if (in.position.x < p.killX) { discard_fragment(); }
    OutSingle o; o.color = float4(1, 0, 0, 1); return o;
}

fragment OutDual probeFSDual(VOut in [[stage_in]]) {
    OutDual o; o.color = float4(1, 0, 0, 1); o.blend = float4(1, 1, 1, 1); return o;
}

struct OutDualDepth { float4 color [[color(0), index(0)]]; float4 blend [[color(0), index(1)]]; float depth [[depth(any)]]; };

fragment OutDualDepth probeFSDualDiscardDepth(VOut in [[stage_in]], constant Params &p [[buffer(0)]]) {
    if (in.position.x < p.killX) { discard_fragment(); }
    OutDualDepth o; o.color = float4(1, 0, 0, 1); o.blend = float4(1, 1, 1, 1); o.depth = in.position.z; return o;
}

fragment OutDual probeFSDualDiscard(VOut in [[stage_in]], constant Params &p [[buffer(0)]]) {
    if (in.position.x < p.killX) { discard_fragment(); }
    OutDual o; o.color = float4(1, 0, 0, 1); o.blend = float4(1, 1, 1, 1); return o;
}
)MSL";

struct Params { float depth, w, killX, pad; };

enum Feature : unsigned {
    kDual = 1u << 0,         // second colour output, [[color(0), index(1)]]
    kDualBlend = 1u << 1,    // dual-source blending enabled in the pipeline
    kDiscard = 1u << 2,      // shader contains a (never taken) discard_fragment
    kClamp = 1u << 3,        // MTLDepthClipModeClamp
    kPriorDraw = 1u << 4,    // a no-depth draw first in the same pass
    kShaderWrite = 1u << 5,  // depth texture usage includes ShaderWrite
    kPerspW = 1u << 6,       // clip-space w = 2 instead of 1
    kFeatureCount = 7,
    kBlendOneZero = 1u << 7, // blending enabled with factors One/Zero
    kBlendSrc1Max = 1u << 8, // colour One/Zero; alpha uses Max (factors ignored) with Source1 factors
    kBlendSrc1Masked = 1u << 9, // colour One/Zero; alpha blended with Source1 factors but not written
    kDepthOut = 1u << 10     // shader writes its own depth ([[depth(any)]] = position.z)
};

static const char *kFeatureNames[kFeatureCount] = {
    "dual-output", "dual-blend", "discard", "depth-clamp", "prior-no-depth-draw", "depth-shaderwrite", "w=2"
};

static std::string describe(unsigned mask) {
    if (mask == 0) return "baseline";
    std::string s;
    for (unsigned i = 0; i < kFeatureCount; i++) {
        if (mask & (1u << i)) {
            if (!s.empty()) s += " + ";
            s += kFeatureNames[i];
        }
    }
    if (mask & kBlendOneZero) s += " + blend-one-zero";
    if (mask & kBlendSrc1Max) s += " + blend-src1-max";
    if (mask & kBlendSrc1Masked) s += " + blend-src1-masked";
    if (mask & kDepthOut) s += " + shader-depth";
    return s;
}

int main() {
    @autoreleasepool {
        // Command-line tools get no default device unless CoreGraphics is
        // loaded, so fall back to the first device in the list.
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (device == nil) {
            NSArray<id<MTLDevice>> *devices = MTLCopyAllDevices();
            if (devices.count > 0) device = devices[0];
        }
        if (device == nil) {
            std::fprintf(stderr, "No Metal device\n");
            return 1;
        }
        std::printf("Device: %s\n", device.name.UTF8String);
        NSError *error = nil;
        id<MTLLibrary> library = [device newLibraryWithSource:kShaderSource options:nil error:&error];
        if (library == nil) {
            std::fprintf(stderr, "Shader compile failed: %s\n", error.localizedDescription.UTF8String);
            return 1;
        }
        id<MTLCommandQueue> queue = [device newCommandQueue];
        const NSUInteger size = 64;

        MTLDepthStencilDescriptor *writeDesc = [MTLDepthStencilDescriptor new];
        writeDesc.depthCompareFunction = MTLCompareFunctionAlways;
        writeDesc.depthWriteEnabled = YES;
        id<MTLDepthStencilState> writeState = [device newDepthStencilStateWithDescriptor:writeDesc];
        MTLDepthStencilDescriptor *noDepthDesc = [MTLDepthStencilDescriptor new];
        noDepthDesc.depthCompareFunction = MTLCompareFunctionAlways;
        noDepthDesc.depthWriteEnabled = NO;
        id<MTLDepthStencilState> noDepthState = [device newDepthStencilStateWithDescriptor:noDepthDesc];

        // Single features first, then everything together, then everything but one.
        std::vector<unsigned> masks = { 0 };
        for (unsigned i = 0; i < kFeatureCount; i++) masks.push_back(1u << i);
        const unsigned all = (1u << kFeatureCount) - 1;
        masks.push_back(all);
        for (unsigned i = 0; i < kFeatureCount; i++) masks.push_back(all & ~(1u << i));
        // The combination that lost depth on Intel Iris Plus (macOS 11), smallest form first,
        // then with the One/Zero blending workaround.
        masks.push_back(kDual | kDiscard);
        masks.push_back(kDual | kDiscard | kBlendOneZero);
        masks.push_back(all & ~kDualBlend);
        masks.push_back((all & ~kDualBlend) | kBlendOneZero);
        // Further candidate fixes.
        for (unsigned fix : { kBlendSrc1Max, kBlendSrc1Masked, kDepthOut }) {
            masks.push_back(kDual | kDiscard | fix);
            masks.push_back((all & ~kDualBlend) | fix);
        }

        int failures = 0;
        for (unsigned mask : masks) {
            if ((mask & kDualBlend) && !(mask & kDual)) continue;  // blending needs the second output

            MTLTextureDescriptor *colorDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                width:size height:size mipmapped:NO];
            colorDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            colorDesc.storageMode = MTLStorageModePrivate;
            id<MTLTexture> color = [device newTextureWithDescriptor:colorDesc];

            MTLTextureDescriptor *depthDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                width:size height:size mipmapped:NO];
            depthDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead |
                ((mask & kShaderWrite) ? MTLTextureUsageShaderWrite : 0);
            depthDesc.storageMode = MTLStorageModePrivate;
            id<MTLTexture> depth = [device newTextureWithDescriptor:depthDesc];

            NSString *fsName = (mask & kDepthOut) ? @"probeFSDualDiscardDepth" : (mask & kDual) ? ((mask & kDiscard) ? @"probeFSDualDiscard" : @"probeFSDual")
                                              : ((mask & kDiscard) ? @"probeFSDiscard" : @"probeFS");
            MTLRenderPipelineDescriptor *pd = [MTLRenderPipelineDescriptor new];
            pd.vertexFunction = [library newFunctionWithName:@"probeVS"];
            pd.fragmentFunction = [library newFunctionWithName:fsName];
            pd.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
            if (mask & kDualBlend) {
                pd.colorAttachments[0].blendingEnabled = YES;
                pd.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSource1Alpha;
                pd.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSource1Alpha;
                pd.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSource1Alpha;
                pd.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSource1Alpha;
            }
            if ((mask & kBlendOneZero) && !(mask & kDualBlend)) {
                pd.colorAttachments[0].blendingEnabled = YES;
                pd.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
                pd.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorZero;
                pd.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
                pd.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorZero;
            }
            if (mask & (kBlendSrc1Max | kBlendSrc1Masked)) {
                MTLRenderPipelineColorAttachmentDescriptor *a = pd.colorAttachments[0];
                a.blendingEnabled = YES;
                a.sourceRGBBlendFactor = MTLBlendFactorOne;
                a.destinationRGBBlendFactor = MTLBlendFactorZero;
                a.sourceAlphaBlendFactor = MTLBlendFactorSource1Alpha;
                a.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSource1Alpha;
                if (mask & kBlendSrc1Max) a.alphaBlendOperation = MTLBlendOperationMax;
                if (mask & kBlendSrc1Masked) a.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
            }
            pd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            id<MTLRenderPipelineState> pipeline = [device newRenderPipelineStateWithDescriptor:pd error:&error];
            if (pipeline == nil) {
                std::printf("%-70s pipeline failed: %s\n", describe(mask).c_str(), error.localizedDescription.UTF8String);
                failures++;
                continue;
            }

            MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.colorAttachments[0].texture = color;
            rp.colorAttachments[0].loadAction = MTLLoadActionClear;
            rp.colorAttachments[0].storeAction = MTLStoreActionStore;
            rp.depthAttachment.texture = depth;
            rp.depthAttachment.loadAction = MTLLoadActionClear;
            rp.depthAttachment.clearDepth = 0.5;
            rp.depthAttachment.storeAction = MTLStoreActionStore;

            id<MTLCommandBuffer> cb = [queue commandBuffer];
            id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rp];
            Params params = { 0.25f, (mask & kPerspW) ? 2.0f : 1.0f, -1.0f, 0.0f };
            [enc setRenderPipelineState:pipeline];
            [enc setDepthClipMode:(mask & kClamp) ? MTLDepthClipModeClamp : MTLDepthClipModeClip];
            [enc setVertexBytes:&params length:sizeof(params) atIndex:0];
            [enc setFragmentBytes:&params length:sizeof(params) atIndex:0];
            if (mask & kPriorDraw) {
                // A draw that does not touch depth (like RT64's 2D background), at another depth.
                Params prior = params;
                prior.depth = 0.75f;
                [enc setDepthStencilState:noDepthState];
                [enc setVertexBytes:&prior length:sizeof(prior) atIndex:0];
                [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
                [enc setVertexBytes:&params length:sizeof(params) atIndex:0];
            }
            [enc setDepthStencilState:writeState];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
            [enc endEncoding];

            id<MTLBuffer> readback = [device newBufferWithLength:size * size * sizeof(float) options:MTLResourceStorageModeShared];
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            [blit copyFromTexture:depth sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                sourceSize:MTLSizeMake(size, size, 1) toBuffer:readback destinationOffset:0
                destinationBytesPerRow:size * sizeof(float) destinationBytesPerImage:size * size * sizeof(float)];
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];

            const float *values = static_cast<const float *>(readback.contents);
            const float center = values[(size / 2) * size + size / 2];
            const bool ok = center > 0.24f && center < 0.26f;
            if (!ok) failures++;
            std::printf("%-70s depth=%.4f %s\n", describe(mask).c_str(), center,
                ok ? "OK" : (center == 0.5f ? "LOST (still the clear value)" : "WRONG"));
        }
        std::printf("%s\n", failures == 0 ? "All variants recorded depth." : "Some variants lost depth; see above.");
        return 0;
    }
}
