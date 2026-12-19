#version 460

// Flat and per-vertex colored shapes: rectangles, glyph features, meshes
layout (location = 0) in vec2 vUv;
layout (location = 1) in vec4 vColor;

layout (location = 0) out vec4 outColor;

void main()
{
	outColor = vColor;
}
