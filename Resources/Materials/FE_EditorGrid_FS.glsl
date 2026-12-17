in vec2 GroundPosition;

@CameraPosition@

out vec4 OutColor;

const vec3 LineColor = vec3(0.62, 0.65, 0.70);
const vec3 AxisXColor = vec3(0.88, 0.35, 0.35);
const vec3 AxisZColor = vec3(0.35, 0.56, 0.88);

float GetLinesAlpha(float CellSize, float WidthInPixels, vec2 PixelSize)
{
	vec2 DistanceInPixels = abs(fract(GroundPosition / CellSize - 0.5) - 0.5) * CellSize / PixelSize;
	vec2 Alpha = clamp(WidthInPixels * 0.5 + 0.5 - DistanceInPixels, 0.0, 1.0);
	// Lines fade out when a cell is only a few pixels wide, to prevent flickering.
	Alpha *= 1.0 - smoothstep(0.08, 0.35, PixelSize / CellSize);
	return max(Alpha.x, Alpha.y);
}

void main(void)
{
	vec2 PixelSize = max(vec2(length(vec2(dFdx(GroundPosition.x), dFdy(GroundPosition.x))), length(vec2(dFdx(GroundPosition.y), dFdy(GroundPosition.y)))), 1e-7);

	// One line each meter and a stronger one each 10 meters.
	vec3 Color = LineColor;
	float Alpha = max(GetLinesAlpha(1.0, 1.0, PixelSize) * 0.32, GetLinesAlpha(10.0, 1.4, PixelSize) * 0.7);

	vec2 AxesAlpha = clamp(1.5 - abs(GroundPosition) / PixelSize, 0.0, 1.0) * 0.9;
	Color = mix(Color, AxisXColor, AxesAlpha.y);
	Color = mix(Color, AxisZColor, AxesAlpha.x);
	Alpha = max(Alpha, max(AxesAlpha.x, AxesAlpha.y));

	float FadeDistance = max(60.0, abs(FECameraPosition.y) * 25.0);
	float DistanceToCamera = length(vec3(GroundPosition.x, 0.0, GroundPosition.y) - FECameraPosition);
	Alpha *= 1.0 - smoothstep(FadeDistance * 0.25, FadeDistance, DistanceToCamera);
	if (Alpha < 0.004)
		discard;

	OutColor = vec4(Color, Alpha);
}