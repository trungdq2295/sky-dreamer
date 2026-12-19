// Inputs: N ground normal, P position and C camera in cm. Mode 0 returns color, 1 returns the normal.
struct FSnow
{
	float Hash(float2 p)
	{
		float3 q = frac(p.xyx * 0.1031);
		q += dot(q, q.yzx + 33.33);
		return frac((q.x + q.y) * q.z);
	}
	float Noise(float2 p)
	{
		float2 i = floor(p), f = p - i;
		f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + 1), f.x), f.y);
	}
	float Fractal(float2 p)
	{
		float total = 0, size = 0.5;
		for (int i = 0; i < 4; i++)
		{
			total += size * Noise(p);
			p = float2(p.x * 1.62 - p.y * 1.18, p.x * 1.18 + p.y * 1.62) + 17.3;
			size *= 0.5;
		}
		return total;
	}
	float Drifts(float2 p) { return 16 * Noise(p / 310) + 5 * Noise(p / 97 + 5.2) + 0.8 * Noise(p / 23); }
	float3 Color(float3 n, float3 p)
	{
		float patches = (Fractal(p.xy / 5200) - 0.47) * 0.45 + (Fractal(p.xy / 700 + p.z / 1900) - 0.47) * 0.30;
		float snow = smoothstep(0.60, 0.74, n.z + patches);
		float3 rock = float3(0.040, 0.042, 0.048) * (0.6 + 0.9 * Fractal(float2(p.x + p.y, p.z * 2.5) / 420));
		return lerp(rock, float3(0.82, 0.86, 0.92) * (0.88 + 0.16 * Fractal(p.xy / 260)), snow);
	}
	float3 Normal(float3 n, float3 p, float3 c)
	{
		float near = exp(-length(p - c) / 5000);
		float here = Drifts(p.xy);
		float2 slope = float2(Drifts(p.xy + float2(6, 0)) - here, Drifts(p.xy + float2(0, 6)) - here) / 6;
		return normalize(n - float3(slope * near, 0));
	}
};
FSnow Snow;
return Mode < 0.5 ? Snow.Color(N, P) : Snow.Normal(N, P, C);
