in vec2 UV;
flat in float OwnerIsSelected;

uniform vec3 BaseColor;
uniform float IconSizeInPixels;
@MaterialTextures@

out vec4 OutColor;

float GetIconAlpha(vec2 PictureUV)
{
	// Closer to the edge than a pixel of the screen, the other side of the picture would be mixed in.
	float Edge = 1.0 / IconSizeInPixels;
	if (PictureUV.x < Edge || PictureUV.y < Edge || PictureUV.x > 1.0 - Edge || PictureUV.y > 1.0 - Edge)
		return 0.0;

	return texture(textures[textureBindings[0]], PictureUV).a;
}

// Largest alpha of the picture on a circle around this pixel.
float GetLargestAlphaAround(float RadiusInPixels, float FirstAngle)
{
	float Result = 0.0;
	for (int i = 0; i < 8; i++)
	{
		float Angle = FirstAngle + 0.785398 * float(i);
		Result = max(Result, GetIconAlpha(UV + vec2(cos(Angle), sin(Angle)) * RadiusInPixels / IconSizeInPixels));
	}

	return Result;
}

void main(void)
{
	// Dark outline keeps icons visible on a bright background.
	vec3 OutlineColor = vec3(0.06, 0.07, 0.09);
	float OutlineAlpha = GetLargestAlphaAround(1.0, 0.0);

	// Icon of a selected entity has a thicker outline in the color of the selection halo.
	if (OwnerIsSelected > 0.5)
	{
		OutlineColor = vec3(1.0, 0.25, 0.0);
		OutlineAlpha = max(OutlineAlpha, GetLargestAlphaAround(2.0, 0.39));
	}

	float IconAlpha = GetIconAlpha(UV);
	float Alpha = IconAlpha + OutlineAlpha * (1.0 - IconAlpha);
	if (Alpha < 0.02)
		discard;

	OutColor = vec4(mix(OutlineColor, BaseColor, IconAlpha / Alpha), Alpha);
}