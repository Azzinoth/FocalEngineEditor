@In_Position@
@In_Color@
@In_Normal@
@In_Tangent@
@In_UV@

@WorldMatrix@
@ViewMatrix@
@ProjectionMatrix@

uniform int Mode;

out vec3 Color;
out vec3 Normal;
out vec3 Tangent;
out vec2 UV;

void main(void)
{
	Color = FEColor;
	Normal = FENormal;
	Tangent = FETangent;
	UV = FETexCoord;

	gl_Position = FEProjectionMatrix * FEViewMatrix * FEWorldMatrix * vec4(FEPosition, 1.0);
	// UV layout: vertices are at their UV coordinates, a tenth of the picture is left around the square of UV from 0 to 1.
	if (Mode == 5)
		gl_Position = vec4((FETexCoord * 2.0 - 1.0) * 0.8, 0.0, 1.0);
}