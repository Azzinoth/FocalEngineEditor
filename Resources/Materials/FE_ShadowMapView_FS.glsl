in vec2 textureCoords;

// Sides are in order of OpenGL: +X, -X, +Y, -Y, +Z, -Z.
layout(binding = 0) uniform samplerCube CubeDepth;
layout(binding = 1) uniform sampler2D CascadeDepth0;
layout(binding = 2) uniform sampler2D CascadeDepth1;
layout(binding = 3) uniform sampler2D CascadeDepth2;
layout(binding = 4) uniform sampler2D CascadeDepth3;

// 0 - shapes, 1 - distance, 2 - raw depth, 3 - distance as a number.
uniform float ViewType;
uniform float IsDirectional;
uniform vec2 PictureSize;
// One cell is a side of the cube or a cascade, position in cells is from the left top corner of the map.
uniform vec2 CenterInCells;
uniform float CellSize;
uniform float PixelsInCell;
uniform float IsCellRendered[6];
uniform vec2 ShownRange;

uniform float NearPlane;
uniform float FarPlane;
uniform vec3 ConeDirection;
uniform float ConeCos;

// Corners of cascades in the view space of the light.
uniform vec3 CascadeStart[4];
uniform vec3 CascadeEnd[4];

out vec4 OutColor;

int GetPart(ivec2 Cell)
{
	if (IsDirectional > 0.5)
	{
		if (any(lessThan(Cell, ivec2(0))) || any(greaterThan(Cell, ivec2(1))))
			return -1;

		return Cell.y * 2 + Cell.x;
	}

	const int MiddleRow[4] = int[4](1, 5, 0, 4);
	if (Cell.y == 1 && Cell.x >= 0 && Cell.x <= 3)
		return MiddleRow[Cell.x];

	if (Cell.x == 1 && Cell.y == 0)
		return 2;

	if (Cell.x == 1 && Cell.y == 2)
		return 3;

	return -1;
}

// Position goes from -1 to 1 to the right and up, as the side is seen from the light.
vec3 GetSideDirection(int Side, vec2 Position)
{
	if (Side == 0)
		return vec3(1.0, Position.y, Position.x);

	if (Side == 1)
		return vec3(-1.0, Position.y, -Position.x);

	if (Side == 2)
		return vec3(Position.x, 1.0, Position.y);

	if (Side == 3)
		return vec3(Position.x, -1.0, -Position.y);

	if (Side == 4)
		return vec3(-Position.x, Position.y, 1.0);

	return vec3(Position.x, Position.y, -1.0);
}

float GetCascadeDepth(int Cascade, ivec2 Pixel)
{
	if (Cascade == 0)
		return texelFetch(CascadeDepth0, Pixel, 0).r;

	if (Cascade == 1)
		return texelFetch(CascadeDepth1, Pixel, 0).r;

	if (Cascade == 2)
		return texelFetch(CascadeDepth2, Pixel, 0).r;

	return texelFetch(CascadeDepth3, Pixel, 0).r;
}

// Position is relative to the light, or in the view space of the light if it is directional. Depth is in w.
vec4 GetPlace(int Part, vec2 Pixel)
{
	vec2 PositionInCell = (Pixel + 0.5) / PixelsInCell;
	if (IsDirectional > 0.5)
	{
		float Depth = GetCascadeDepth(Part, clamp(ivec2(Pixel), ivec2(0), ivec2(PixelsInCell) - 1));
		return vec4(mix(CascadeStart[Part], CascadeEnd[Part], vec3(PositionInCell, Depth)), Depth);
	}

	vec3 Direction = GetSideDirection(Part, PositionInCell * 2.0 - 1.0);
	float Depth = textureLod(CubeDepth, Direction, 0.0).r;
	float DistanceAlongAxis = 2.0 * NearPlane * FarPlane / (FarPlane + NearPlane - (Depth * 2.0 - 1.0) * (FarPlane - NearPlane));
	return vec4(Direction / max(abs(Direction.x), max(abs(Direction.y), abs(Direction.z))) * DistanceAlongAxis, Depth);
}

// The shorter difference is used, so the normal is right at edges of objects.
vec3 GetNormal(int Part, vec2 Pixel, vec3 Position)
{
	vec3 Right = GetPlace(Part, Pixel + vec2(1.0, 0.0)).xyz - Position;
	vec3 Left = Position - GetPlace(Part, Pixel - vec2(1.0, 0.0)).xyz;
	vec3 Up = GetPlace(Part, Pixel + vec2(0.0, 1.0)).xyz - Position;
	vec3 Down = Position - GetPlace(Part, Pixel - vec2(0.0, 1.0)).xyz;
	return normalize(cross(dot(Right, Right) < dot(Left, Left) ? Right : Left, dot(Up, Up) < dot(Down, Down) ? Up : Down));
}

// Blue, green, yellow, red.
vec3 GetHeatColor(float Value)
{
	vec4 Powers = vec4(1.0, Value, Value * Value, Value * Value * Value);
	vec2 HighPowers = Powers.zw * Powers.z;
	return clamp(vec3(dot(Powers, vec4(0.1357, 4.6154, -42.6603, 132.1311)) + dot(HighPowers, vec2(-152.9424, 59.2864)),
					  dot(Powers, vec4(0.0914, 2.1942, 4.8430, -14.1850)) + dot(HighPowers, vec2(4.2773, 2.8296)),
					  dot(Powers, vec4(0.1067, 12.6419, -60.5820, 110.3628)) + dot(HighPowers, vec2(-89.9031, 27.3482))), 0.0, 1.0);
}

vec3 GetPixelColor(int Part, vec2 Pixel)
{
	vec4 Place = GetPlace(Part, Pixel);
	vec3 LightRay = IsDirectional > 0.5 ? vec3(0.0, 0.0, -1.0) : normalize(Place.xyz);
	float Distance = IsDirectional > 0.5 ? -Place.z : length(Place.xyz);
	float RelativeDistance = clamp((Distance - ShownRange.x) / max(ShownRange.y - ShownRange.x, 0.0001), 0.0, 1.0);

	vec3 Color = vec3(0.075, 0.09, 0.135);
	if (ViewType > 1.5)
	{
		Color = vec3(Place.w);
	}
	else if (Place.w < 1.0)
	{
		if (ViewType > 0.5)
		{
			Color = GetHeatColor(0.94 - 0.88 * RelativeDistance);
		}
		else
		{
			Color = vec3(mix(1.0, 0.2, pow(RelativeDistance, 0.8))) * (0.32 + 0.68 * abs(dot(GetNormal(Part, Pixel, Place.xyz), LightRay)));
		}
	}

	// Outside of the cone of a spot light.
	if (IsDirectional < 0.5 && dot(LightRay, ConeDirection) < ConeCos)
		Color *= 0.38;

	return Color;
}

void main(void)
{
	vec2 PositionInCells = CenterInCells + (vec2(textureCoords.x, 1.0 - textureCoords.y) - 0.5) * PictureSize / CellSize;
	ivec2 Cell = ivec2(floor(PositionInCells));
	int Part = GetPart(Cell);
	if (Part < 0)
	{
		OutColor = vec4(0.0);
		return;
	}

	if (IsCellRendered[Part] < 0.5)
	{
		float Stripe = step(0.5, fract((gl_FragCoord.x + gl_FragCoord.y) / 14.0));
		OutColor = vec4(mix(vec3(0.10, 0.11, 0.125), vec3(0.135, 0.145, 0.165), Stripe), ViewType > 2.5 ? 0.0 : 1.0);
		return;
	}

	vec2 PositionInCell = PositionInCells - vec2(Cell);
	PositionInCell.y = 1.0 - PositionInCell.y;
	if (ViewType > 2.5)
	{
		vec4 Place = GetPlace(Part, floor(PositionInCell * PixelsInCell));
		OutColor = vec4(IsDirectional > 0.5 ? -Place.z : length(Place.xyz), 0.0, 0.0, Place.w < 1.0 ? 1.0 : 0.0);
		return;
	}

	// Several pixels of the map are mixed when they are smaller than a pixel of the picture.
	float SamplesInRow = clamp(ceil(PixelsInCell / CellSize), 1.0, 4.0);
	vec3 Sum = vec3(0.0);
	for (float Y = 0.0; Y < SamplesInRow; Y++)
	{
		for (float X = 0.0; X < SamplesInRow; X++)
		{
			vec2 Offset = ((vec2(X, Y) + 0.5) / SamplesInRow - 0.5) / CellSize;
			vec2 Pixel = clamp(floor((PositionInCell + Offset) * PixelsInCell), vec2(0.0), vec2(PixelsInCell - 1.0));
			Sum += GetPixelColor(Part, Pixel);
		}
	}

	OutColor = vec4(Sum / (SamplesInRow * SamplesInRow), 1.0);
}