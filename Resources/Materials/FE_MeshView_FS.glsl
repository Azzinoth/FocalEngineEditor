in vec3 Color;
in vec3 Normal;
in vec3 Tangent;
in vec2 UV;

// Index of the surface mode in the list of the mesh view window, 5 is UV layout.
uniform int Mode;

// Outputs of G-buffer of the renderer, all of them are written to not leave garbage for the lighting pass.
layout (location = 0) out vec4 outColor;
layout (location = 1) out vec3 gPosition;
layout (location = 2) out vec3 gNormal;
layout (location = 3) out vec4 gAlbedo;
layout (location = 4) out vec4 gMaterialProperties;
layout (location = 5) out vec4 gShaderProperties;
layout (location = 6) out vec2 gMotionVectors;

void main(void)
{
	vec3 Result = vec3(1.0, 0.0, 1.0);
	if (Mode == 1)
	{
		Result = normalize(Normal) * 0.5 + 0.5;
	}
	else if (Mode == 2)
	{
		Result = normalize(Tangent) * 0.5 + 0.5;
	}
	else if (Mode == 3)
	{
		Result = Color;
	}
	else if (Mode == 4)
	{
		// 8 x 8 squares in one UV tile, red grows with U and green with V.
		vec2 Square = floor(UV * 8.0);
		Result = vec3(fract(UV), 0.3) * (mod(Square.x + Square.y, 2.0) < 0.5 ? 1.0 : 0.55);
	}
	else if (Mode == 5)
	{
		Result = vec3(0.0, 0.64, 0.91);
	}

	// Checker gets a little shading, so shape of the mesh is seen.
	if (Mode == 4 && length(Normal) > 0.0)
		Result *= 0.65 + 0.35 * max(dot(normalize(Normal), normalize(vec3(0.3, 1.0, 0.5))), 0.0);

	// Renderer applies exposure and gamma to the picture, the inverse of them keeps the color as it is.
	outColor = vec4(-log(1.0 - pow(clamp(Result, 0.0, 0.999), vec3(2.2))), 1.0);
	// Lighting pass does not light a pixel with shader properties other than 0 and 1, it shows albedo of the pixel.
	gAlbedo = outColor;
	gShaderProperties = vec4(0.5);
	gPosition = vec3(0.0);
	gNormal = vec3(0.0, 1.0, 0.0);
	gMaterialProperties = vec4(0.0);
	gMotionVectors = vec2(0.0);
}