// SPDX-License-Identifier: BSD-3-Clause
//
// The glass's blur, down (GlassSurface), on the first pass's texture
// (glassblurh.frag), and the rest of what MultiEffect did: the saturation,
// and the window's own shape (its rounded corners, by their distance: no
// mask texture), at the window's opacity.
#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // One texel of source along this pass, in texture coordinates.
    vec2 texel;
    // The Gaussian's sigma, in texels.
    float sigma;
    // MultiEffect's saturation: -1 grey, 0 as it is, 1 twice as vivid.
    float saturation;
    // This item's size, and the window's rectangle inside it (x, y, w, h),
    // in its own units.
    vec2 itemSize;
    vec4 bounds;
    // The window's corners, and how soft its edge is, in the same units.
    float radius;
    float feather;
};

layout(binding = 1) uniform sampler2D source;

// Distance from p to a rectangle of half size b and corners r (negative
// inside), both centred on the origin.
float roundedBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + vec2(r);
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

void main() {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int i = -16; i <= 16; ++i) {
        float x = float(i);
        float w = exp(-x * x / (2.0 * sigma * sigma));
        sum += texture(source, qt_TexCoord0 + texel * x) * w;
        total += w;
    }
    vec4 color = sum / total;
    float grey = dot(color.rgb, vec3(0.299, 0.587, 0.114));
    color.rgb = mix(vec3(grey), color.rgb, 1.0 + saturation);
    vec2 p = qt_TexCoord0 * itemSize - (bounds.xy + 0.5 * bounds.zw);
    float d = roundedBox(p, 0.5 * bounds.zw, radius);
    float inside = 1.0 - smoothstep(-feather, feather, d);
    fragColor = color * inside * qt_Opacity;
}
