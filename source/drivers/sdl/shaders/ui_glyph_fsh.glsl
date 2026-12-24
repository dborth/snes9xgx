#version 450

// Single channel glyph coverage: the vertex color's rgb with coverage as alpha
layout (set = 2, binding = 0) uniform sampler2D tex;

layout (location = 0) in vec2 vUv;
layout (location = 1) in vec4 vColor;

layout (location = 0) out vec4 outColor;

void main()
{
	outColor = vec4(vColor.rgb, vColor.a * texture(tex, vUv).r);
}
