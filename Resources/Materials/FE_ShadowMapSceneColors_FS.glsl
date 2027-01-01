in vec2 textureCoords;

layout(binding = 0) uniform sampler2D SceneColor;
layout(binding = 1) uniform sampler2D ScenePositions;
layout(binding = 2) uniform sampler2D SceneDepth;

// Colors of sides of the cube or of cascades.
uniform vec3 PartColors[6];
uniform float IsDirectional;

uniform vec3 LightPosition;
uniform float FarPlane;
uniform vec3 ConeDirection;
uniform float ConeCos;

uniform mat4 LightView;
uniform vec3 CascadeStart[4];
uniform vec3 CascadeEnd[4];
// 0.0 for cascades that are not used.
uniform float CascadeReach[4];
uniform vec3 CascadesCameraPosition;
uniform float CascadeBorder;

out vec4 OutColor;

int GetSide(vec3 LightToPlace)
{
	vec3 Size = abs(LightToPlace);
	if (Size.x >= Size.y && Size.x >= Size.z)
		return LightToPlace.x > 0.0 ? 0 : 1;

	if (Size.y >= Size.z)
		return LightToPlace.y > 0.0 ? 2 : 3;

	return LightToPlace.z > 0.0 ? 4 : 5;
}

// The same choice as in FE_PBR_FS_DEFERRED.glsl.
int GetCascade(vec3 Position)
{
	vec3 PositionInLightView = (LightView * vec4(Position, 1.0)).xyz;
	for (int i = 0; i < 4; i++)
	{
		vec3 PositionInCascade = (PositionInLightView - CascadeStart[i]) / (CascadeEnd[i] - CascadeStart[i]);
		bool bInside = all(greaterThan(PositionInCascade, vec3(vec2(CascadeBorder), 0.0))) && all(lessThan(PositionInCascade, vec3(vec2(1.0 - CascadeBorder), 1.0)));
		if (bInside && distance(Position, CascadesCameraPosition) <= CascadeReach[i])
			return i;
	}

	return -1;
}

void main(void)
{
	OutColor = vec4(0.0);

	ivec2 Pixel = ivec2(textureCoords * textureSize(ScenePositions, 0));
	if (texelFetch(SceneDepth, Pixel, 0).r == 1.0)
		return;

	vec3 Position = texelFetch(ScenePositions, Pixel, 0).xyz;
	vec3 LightToPlace = Position - LightPosition;
	int Part = -1;
	if (IsDirectional > 0.5)
	{
		Part = GetCascade(Position);
	}
	else if (length(LightToPlace) < FarPlane && dot(normalize(LightToPlace), ConeDirection) >= ConeCos)
	{
		Part = GetSide(LightToPlace);
	}

	if (Part < 0)
		return;

	vec3 Color = texture(SceneColor, textureCoords).rgb;
	OutColor = vec4(mix(Color, PartColors[Part] * (0.15 + 1.1 * dot(Color, vec3(0.4))), 0.62), 1.0);
}