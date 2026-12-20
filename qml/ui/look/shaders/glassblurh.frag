// SPDX-License-Identifier: BSD-3-Clause
//
// The glass's blur, across (GlassSurface): a Gaussian along texel, over the
// backdrop's capture at a quarter of the window's size. The second pass
// (glassblurv.frag) goes down and finishes it. Two passes this small take
// the place of MultiEffect's four levels at the window's own size (the
// user, 2026-12-20: "Desfoque próprio, mesmo raio").
#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // One texel of source along this pass, in texture coordinates.
    vec2 texel;
    // The Gaussian's sigma, in texels (16 taps each side reach 3 of them).
    float sigma;
};

layout(binding = 1) uniform sampler2D source;

void main() {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int i = -16; i <= 16; ++i) {
        float x = float(i);
        float w = exp(-x * x / (2.0 * sigma * sigma));
        sum += texture(source, qt_TexCoord0 + texel * x) * w;
        total += w;
    }
    fragColor = sum / total;
}
