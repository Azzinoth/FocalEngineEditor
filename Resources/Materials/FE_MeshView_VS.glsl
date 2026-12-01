@In_Position@
@In_Color@
@In_Normal@
@In_Tangent@
@In_UV@

@WorldMatrix@
@ViewMatrix@
@ProjectionMatrix@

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
}