#version 460

// ScaleFX pass 0 of 0..4: color distance metrics
// Algorithm by Sp00kyFox. Ported from libretro slang-shaders
// (edge-smoothing/scalefx) to deko3d GLSL (uam).
//
// Inputs: binding 0 = emulator frame (RGBA8)
// Output: source size, RGBA32F
//
/*
Copyright (c) 2016 Sp00kyFox - ScaleFX@web.de

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
*/

layout (location = 0) out vec4 FragColor;
layout (set = 2, binding = 0) uniform sampler2D uSource;

// Texel at (p + offset), clamped to the edge. Independent of the bound sampler
vec4 fetch(sampler2D t, ivec2 p)
{
	return texelFetch(t, clamp(p, ivec2(0), textureSize(t, 0) - 1), 0);
}

// Reference: http://www.compuphase.com/cmetric.htm
float dist(vec3 A, vec3 B)
{
	float r = 0.5 * (A.r + B.r);
	vec3 d = A - B;
	vec3 c = vec3(2 + r, 4, 3 - r);

	return sqrt(dot(c*d, d)) / 3;
}


void main()
{
	ivec2 p = ivec2(gl_FragCoord.xy);

	/*	grid		metric

		A B C		x y z
		  E F		  o w
	*/


#define TEX(x, y) fetch(uSource, p + ivec2(x, y)).rgb

	// read texels
	vec3 A = TEX(-1,-1);
	vec3 B = TEX( 0,-1);
	vec3 C = TEX( 1,-1);
	vec3 E = TEX( 0, 0);
	vec3 F = TEX( 1, 0);

	// output
	FragColor = vec4(dist(E,A), dist(E,B), dist(E,C), dist(E,F));
}
