// Snow clouds across the whole sky. Inputs: D view direction, T seconds, Snow 0 to 1, Brightness. Returns color in nits and opacity.
struct FClouds
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p), f = frac(p);
		f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + 1), f.x), f.y);
	}
	float Layers(float2 p)
	{
		float sum = 0, part = 0.5;
		for (int i = 0; i < 5; i++)
		{
			sum += part * Noise(p);
			p = float2(0.8 * p.x - 0.6 * p.y, 0.6 * p.x + 0.8 * p.y) * 2.07 + 11.3;
			part *= 0.5;
		}
		return sum;
	}
};
FClouds Clouds;
float3 d = normalize(D);
float2 p = d.xy / (max(d.z, 0) + 0.16) * 1.3 - float2(0.006, 0.011) * T;
float shape = Clouds.Layers(p + 0.6 * Clouds.Layers(p * 0.5 + T * 0.004));
float cover = smoothstep(0, 0.6, Snow);
float opacity = smoothstep(0.86 - 1.05 * cover, 1.12 - 0.95 * cover, shape + 0.12 * (1 - saturate(d.z * 3)) * cover);
opacity = lerp(opacity * 0.85, 0.97, smoothstep(0.35, 0.8, Snow));
return float4(float3(0.0115, 0.0135, 0.0165) * Brightness * (0.65 + 0.8 * shape), opacity * smoothstep(0, 0.03, Snow));
