@In_Position@
@In_UV@
@In_Instance_Data@

@ViewMatrix@
@ProjectionMatrix@

uniform vec2 ScreenSize;
uniform float IconSizeInPixels;
uniform float IconsAreOnTop;

out vec2 UV;
flat out float OwnerIsSelected;

void main(void)
{
	// Quad is drawn larger than the picture, the extra pixels around it are for the outline.
	const float MarginInPixels = 3.0;
	float QuadScale = 1.0 + 2.0 * MarginInPixels / IconSizeInPixels;

	// With UV of the plane mesh as it is, the picture lies on its side.
	UV = (vec2(FETexCoord.y, FETexCoord.x) - 0.5) * QuadScale + 0.5;

	// Scale of an instance is not used for drawing, it is a mark, instance of a selected owner has a larger one.
	OwnerIsSelected = length(FEInstanceData[0].xyz) > 0.0015 ? 1.0 : 0.0;

	// Only position of an instance is used: icon faces the camera and has the same size on the screen at any distance.
	vec4 CenterInView = FEViewMatrix * vec4(FEInstanceData[3].xyz, 1.0);
	float HalfSize = -CenterInView.z * IconSizeInPixels * QuadScale / (ScreenSize.y * FEProjectionMatrix[1][1]);
	CenterInView.xy += FEPosition.xy * HalfSize;
	gl_Position = FEProjectionMatrix * CenterInView;

	// Icon that is closer than the near plane stays cut, as it is without this option.
	if (IconsAreOnTop > 0.5 && gl_Position.z > -gl_Position.w)
		gl_Position.z = -gl_Position.w;
}