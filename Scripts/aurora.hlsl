// Inputs: D view direction (X north, Z up), T seconds, Strength, Mood, Burst 0 to 1, Steps. Returns nits.
struct FAurora
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float x, float row)
	{
		float i = floor(x), f = frac(x);
		f = f * f * (3 - 2 * f);
		return lerp(Hash(float2(i, row)), Hash(float2(i + 1, row)), f);
	}
	// Brightness of the curtains above a ground position in km.
	float Curtains(float2 p, float t, float burst)
	{
		float total = 0;
		for (int i = 0; i < 3; i++)
		{
			float north = i == 0 ? 70 : (i == 1 ? 175 : 340);
			north -= burst * (i == 0 ? 85 : 60);
			float y = p.y + i * 137;
			float fold = 34 * sin(y / 120 + t * 0.013 + i * 2.1)
				+ 13 * sin(y / 34 + 1.8 * sin(y / 71 - t * 0.021) + t * 0.035)
				+ 4 * sin(y / 11 - t * 0.09 + i);
			float width = 5 + i * 3;
			float across = (p.x - north - fold) / width;
			float sheet = exp(-across * across);
			float rays = 0.35 + 0.65 * Noise(y / 2.6 + t * 0.35, i) * (0.5 + Noise(y / 9 - t * 0.22, i + 7));
			float patches = smoothstep(0.08 - 0.4 * burst, 0.7 - 0.2 * burst, Noise(y / 85 + t * 0.016, i + 13));
			total += sheet * rays * patches * (i == 0 ? 1 : 0.75);
		}
		return total;
	}
	float3 March(float3 d, float t, float burst, int steps, float jitter)
	{
		if (d.z < 0.02) return 0;
		const float R = 6371;
		float3 sum = 0;
		float previous = -1;
		for (int i = 0; i < steps; i++)
		{
			float k = (i + jitter) / steps;
			float h = 97 + 190 * k * k;
			float s = -R * d.z + sqrt(R * R * d.z * d.z + 2 * R * h + h * h);
			float ds = previous < 0 ? 0 : min(s - previous, 40);
			previous = s;
			float glow = Curtains(d.xy * s, t, burst) * ds;
			float low = smoothstep(96, 108, h);
			float3 color = float3(0.10, 1.0, 0.36) * low * exp(-max(h - 108, 0) / 32)
				+ float3(0.75, 0.10, 0.42) * 0.30 * smoothstep(125, 210, h) * exp(-max(h - 210, 0) / 60)
				+ float3(0.45, 0.12, 0.85) * 0.22 * exp(-abs(h - 101) / 4);
			sum += color * glow;
		}
		return sum * smoothstep(0.02, 0.16, d.z);
	}
};
FAurora Aurora;
float Jitter = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
return Aurora.March(normalize(D), T, Burst, (int)Steps, Jitter) * Strength * Mood * 0.0032;
