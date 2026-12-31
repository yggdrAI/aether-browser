#version 440
// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
// A pane of frosted glass: what lies behind it, blurred, bent at the edge, tinted and lit from above.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float blur;    // in points of the picture behind
    float rim;     // light on the edge, 0 to 1
    vec2 extent;   // size of the pane
    vec2 texel;    // one point of the picture behind
    vec4 area;     // the part of it behind the pane
    vec4 tint;
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    vec2 p = qt_TexCoord0 * extent, middle = p - extent * 0.5;
    vec2 q = abs(middle) - extent * 0.5 + radius;
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius; // distance to the outline, negative inside
    vec2 away = normalize(middle + vec2(0.001));

    float bend = smoothstep(-18.0, 0.0, d);
    vec2 uv = area.xy + area.zw * qt_TexCoord0 - away * bend * bend * 14.0 * rim * texel;
    float level = max(0.0, log2(max(blur, 1.0) / 2.5));
    vec4 c = vec4(0.0);
    for (int i = 0; i < 16; ++i) { // a spiral of points on a smaller copy
        float r = sqrt((float(i) + 0.5) / 16.0) * blur, a = float(i) * 2.39996;
        c += textureLod(source, uv + vec2(cos(a), sin(a)) * r * texel, level);
    }
    c /= 16.0;
    c.rgb = max(vec3(0.0), mix(vec3(dot(c.rgb, vec3(0.299, 0.587, 0.114))), c.rgb, 1.4));

    vec4 glass = c * (1.0 - tint.a) + tint;
    float line = 1.0 - smoothstep(0.0, 1.3, abs(d + 0.8));
    float lit = 0.28 + 0.72 * max(0.0, dot(away, normalize(vec2(-0.45, -1.0))));
    glass.rgb += rim * (line * lit * 0.34 + bend * max(0.0, -away.y) * 0.05 + (1.0 - qt_TexCoord0.y) * 0.02);
    glass.rgb += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 160.0;
    glass.a = clamp(glass.a, 0.0, 1.0);
    glass.rgb = clamp(glass.rgb, vec3(0.0), vec3(glass.a));
    fragColor = glass * clamp(0.5 - d, 0.0, 1.0) * qt_Opacity;
}
