#version 440
// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0
layout(location = 0) in vec4 position;
layout(location = 1) in vec2 offset;
layout(location = 0) out vec2 away;
layout(std140, binding = 0) uniform buf { mat4 matrix; };
void main() { away = offset; gl_Position = matrix * position; }
