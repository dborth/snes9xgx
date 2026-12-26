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
		// Darken towards the edges of each emulated line. The profile
		// (2 * fract(line) - 1)^2 is averaged over the area of this output row, so
		// gaps stay evenly spaced and equally dark when a line is not a whole
		// number of rows. Fades out below 3 rows per line, off at 2 or less
		float pitch = uOut.y / uScan.y;				// output rows per emulated line
		float width = uScan.y / uOut.y;				// emulated lines per output row
		float a = fract(vUv.y * uScan.y - 0.5 * width);	// row's top edge within its line
		float b = a + width;						// row's bottom edge
		float ga = 2.0 * a - 1.0;
		float gb = 2.0 * fract(b) - 1.0;
		float profile = (floor(b) + 0.5 * (gb * gb * gb - ga * ga * ga)) / (3.0 * width);
		float strength = uScan.x * clamp(pitch - 2.0, 0.0, 1.0);

		FragColor.rgb *= 1.0 - strength * profile;
	}
}
