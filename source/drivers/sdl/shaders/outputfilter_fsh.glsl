#version 450

// Output filter: sharp bilinear sampling and/or scanlines, for the final draw of
// the game quad. Same math as the Switch and Wii U output filters.
//
// Drawn with ui_vsh. Sampler 0 = emulator frame, or the ScaleFX result. Sharp
// bilinear (uOut.z) needs the linear sampler.
//
// SDL_GPU's SPIR-V binding rules: fragment samplers live in descriptor set 2, fragment
// uniform buffers in set 3.
layout (location = 0) in vec2 vUv;
layout (location = 1) in vec4 vColor;

layout (location = 0) out vec4 FragColor;

layout (set = 2, binding = 0) uniform sampler2D uTex;

layout (std140, set = 3, binding = 0) uniform Params
{
	vec4 uOut;	// x, y = game quad size in target pixels, z = 1 for sharp bilinear
	vec4 uScan;	// x = scanline strength (0 = off), y = emulated lines in the quad
};

void main()
{
	vec2 uv = vUv;

	if (uOut.z > 0.5)
	{
		// Point sampling inside each texel, with a one output pixel blend at its edges
		vec2 size = vec2(textureSize(uTex, 0));
		vec2 texel = vUv * size;
		vec2 range = 0.5 - 0.5 / max(uOut.xy / size, vec2(1.0));
		vec2 f = fract(texel) - 0.5;
		uv = (floor(texel) + 0.5 + (f - clamp(f, -range, range)) * max(uOut.xy / size, vec2(1.0))) / size;
	}

	FragColor = texture(uTex, uv);

	if (uScan.x > 0.0)
	{
		// Each emulated line is snapped to whole output rows and darkened towards
		// its edges. Fades out below 3 rows per line, off at 2 or less
		float pitch = uOut.y / uScan.y;				// output rows per emulated line
		float y = floor(vUv.y * uOut.y);			// output row within the quad
		float line = clamp(floor((y + 0.001) * uScan.y / uOut.y), 0.0, uScan.y - 1.0);
		float top = ceil(line * pitch - 0.001);
		float bottom = ceil((line + 1.0) * pitch - 0.001);
		float d = abs(2.0 * (y + 0.5 - top) / max(bottom - top, 1.0) - 1.0);
		float strength = uScan.x * clamp(pitch - 2.0, 0.0, 1.0);

		FragColor.rgb *= 1.0 - strength * d * d;
	}
}
