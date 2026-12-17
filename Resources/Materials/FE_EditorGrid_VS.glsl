@In_Position@

@ViewMatrix@
@ProjectionMatrix@
@CameraPosition@

out vec2 GroundPosition;

void main(void)
{
	// Plane follows the camera, so the grid has no end.
	const float HalfSize = 3000.0;
	GroundPosition = FECameraPosition.xz + FEPosition.xy * HalfSize;
	vec4 PositionInView = FEViewMatrix * vec4(GroundPosition.x, 0.0, GroundPosition.y, 1.0);
	// Grid is drawn a little closer to the camera, to prevent z-fighting with a floor at zero height.
	gl_Position = FEProjectionMatrix * vec4(PositionInView.xyz * 0.998, 1.0);
}