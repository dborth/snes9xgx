#version 450

// One vertex shader for every UI draw. Positions are in normalized device coordinates
// (origin top left, y down), placed by xf: position = in * scale + offset. SDL_GPU's clip
// space has +Y pointing up on every backend, so the result is flipped in y below to put +Y at
// the bottom of the screen.
//
// SDL_GPU's SPIR-V binding rules: vertex uniform buffers live in descriptor set 1.
layout (location = 0) in vec2 inPos;
layout (location = 1) in vec2 inUv;
layout (location = 2) in vec4 inColor;

layout (std140, set = 1, binding = 0) uniform Placement
{
	vec4 xf; // offset.xy, scale.xy
};

layout (location = 0) out vec2 vUv;
layout (location = 1) out vec4 vColor;

void main()
{
	vec2 ndc = inPos * xf.zw + xf.xy;
	gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
	vUv = inUv;
	vColor = inColor;
}
