#version 450

// RGBA images, tinted and faded by the vertex color
// SDL_GPU's SPIR-V binding rules: fragment samplers live in descriptor set 2.
layout (set = 2, binding = 0) uniform sampler2D tex;

layout (location = 0) in vec2 vUv;
layout (location = 1) in vec4 vColor;

layout (location = 0) out vec4 outColor;

void main()
{
	outColor = texture(tex, vUv) * vColor;
}
