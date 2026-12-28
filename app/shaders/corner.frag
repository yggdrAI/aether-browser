#version 440
// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
layout(location = 0) in vec2 away;
layout(location = 0) out vec4 color;
void main()
{
    float d = length(away);
    color = vec4(0.0, 0.0, 0.0, clamp((d - 1.0) / fwidth(d) + 0.5, 0.0, 1.0));
}
