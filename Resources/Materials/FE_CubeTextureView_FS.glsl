in vec2 textureCoords;

layout(binding = 0) uniform samplerCube CubeTexture;
// 0 - look around from inside of the cube, 1 - unfolded sides, 2 - mirror ball.
uniform float ViewType;
uniform vec3 RightDirection;
uniform vec3 UpDirection;
uniform vec3 FrontDirection;
uniform vec2 PictureSize;
uniform float TangentOfHalfAngle;
uniform float MipLevel;
uniform vec3 ShownChannels;
uniform float ShowBorders;

out vec4 OutColor;

// Position goes from -1 to 1 to the right and up, as the side is seen from inside of the cube.
vec3 GetUnfoldedSideDirection(ivec2 Cell, vec2 Position)
{
	if (Cell.y == 0)
		return vec3(Position.x, 1.0, Position.y);

	if (Cell.y == 2)
		return vec3(Position.x, -1.0, -Position.y);

	if (Cell.x == 0)
		return vec3(-1.0, Position.y, -Position.x);

	if (Cell.x == 1)
		return vec3(Position.x, Position.y, -1.0);

	if (Cell.x == 2)
		return vec3(1.0, Position.y, Position.x);

	return vec3(-Position.x, Position.y, 1.0);
}

float GetLargestComponent(vec3 Vector)
{
	return max(abs(Vector.x), max(abs(Vector.y), abs(Vector.z)));
}

void main(void)
{
	vec2 Position = textureCoords * 2.0 - 1.0;
	vec3 Direction = vec3(0.0, 0.0, -1.0);
	float Alpha = 1.0;
	float Brightness = 1.0;
	// Size of a pixel of the picture, side of the cube has size 2.
	float PixelSize = 0.0;

	if (ViewType < 0.5)
	{
		Position.x *= PictureSize.x / PictureSize.y;
		Direction = (RightDirection * Position.x + UpDirection * Position.y) * TangentOfHalfAngle + FrontDirection;
	}
	else if (ViewType < 1.5)
	{
		vec2 PositionInCells = vec2(textureCoords.x, 1.0 - textureCoords.y) * vec2(4.0, 3.0);
		ivec2 Cell = min(ivec2(PositionInCells), ivec2(3, 2));
		if (Cell.x != 1 && Cell.y != 1)
		{
			OutColor = vec4(0.0);
			return;
		}

		vec2 PositionInCell = PositionInCells - vec2(Cell);
		Direction = GetUnfoldedSideDirection(Cell, vec2(PositionInCell.x, 1.0 - PositionInCell.y) * 2.0 - 1.0);
		PixelSize = 2.0 * 4.0 / PictureSize.x;
	}
	else
	{
		Position *= PictureSize / min(PictureSize.x, PictureSize.y) / 0.94;
		float DistanceToCenter = length(Position);
		float BallPixelSize = 2.0 / 0.94 / min(PictureSize.x, PictureSize.y);
		Alpha = 1.0 - smoothstep(1.0 - BallPixelSize * 1.5, 1.0, DistanceToCenter);

		vec3 Normal = vec3(Position, sqrt(max(1.0 - DistanceToCenter * DistanceToCenter, 0.0)));
		vec3 Reflection = vec3(2.0 * Normal.z * Normal.xy, 2.0 * Normal.z * Normal.z - 1.0);
		Direction = RightDirection * Reflection.x + UpDirection * Reflection.y - FrontDirection * Reflection.z;
		// Dark rim makes the ball look round.
		Brightness = mix(0.55, 1.0, smoothstep(1.0, 0.75, DistanceToCenter));
	}

	vec3 PlaceOnCube = Direction / GetLargestComponent(Direction);
	// Neighbour pixels of the unfolded sides can be on different sides, so there size of a pixel is not measured.
	if (PixelSize == 0.0)
		PixelSize = max(length(dFdx(PlaceOnCube)), length(dFdy(PlaceOnCube)));

	float AutomaticMipLevel = log2(max(PixelSize * 0.5 * float(textureSize(CubeTexture, 0).x), 1e-6));
	vec3 Color = textureLod(CubeTexture, Direction, max(AutomaticMipLevel, MipLevel)).rgb;

	// One channel is shown in gray.
	bool bOneChannel = ShownChannels.r + ShownChannels.g + ShownChannels.b == 1.0;
	Color = bOneChannel ? vec3(dot(Color, ShownChannels)) : Color * ShownChannels;

	if (ShowBorders > 0.5)
	{
		// At a border between sides two largest components are equal.
		vec3 Distances = abs(PlaceOnCube);
		float SmallestComponent = min(Distances.x, min(Distances.y, Distances.z));
		float DistanceToBorder = 2.0 + SmallestComponent - Distances.x - Distances.y - Distances.z;
		Color = mix(Color, vec3(1.0), 0.75 * (1.0 - smoothstep(0.6, 1.4, DistanceToBorder / PixelSize)));
	}

	OutColor = vec4(Color * Brightness, Alpha);
}