struct VSInput {
    float3 inPosition;
    float3 inColor;
    float2 inTexCoord;
    float3 inNormals;
};

struct UniformBuffer {
    float4x4 model;
    float4x4 view;
    float4x4 proj;
    float4x4 normalMatrix;
    float4 lightDir;
};
ConstantBuffer<UniformBuffer> ubo;

struct VSOutput
{
    float4 pos : SV_Position;
    float3 fragColor;
    float2 fragTexCoord;
    float3 normal;
};

[shader("vertex")]
VSOutput vertMain(VSInput input) {
    VSOutput output;
    float4 worldPos = mul(ubo.model, float4(input.inPosition, 1.0));
    output.pos = mul(ubo.proj, mul(ubo.view, worldPos));
    output.fragColor = input.inColor;
    output.fragTexCoord = input.inTexCoord;
    // output.normal = normalize(mul((float3x3)ubo.model, input.inNormals));
    output.normal = normalize(mul((float3x3)ubo.normalMatrix, input.inNormals));
    return output;
}

Sampler2D texture;

[shader("fragment")]
float4 fragMain(VSOutput vertIn) : SV_TARGET {
    float4 texColor = texture.Sample(vertIn.fragTexCoord);

    float3 N = normalize(vertIn.normal);
    float3 L = normalize(ubo.lightDir.xyz);

    float ambient = 0.15;
    float diffuse = max(dot(N, L), 0.0);

    float3 lit = texColor.rgb * (ambient + diffuse);
    return float4(lit, texColor.a);
}
