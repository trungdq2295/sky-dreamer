Smoke: two pieces, split at the marks. Top is the top of the chimney, in cm.
// --- Stands a sheet of smoke up over the chimney and turns it to face the player.
float2 away = normalize(C.xy - Top.xy);
float2 side = float2(-away.y, away.x);
return Top + float3(side * (UV.x - 0.5) * 600 + away * Near, (1 - UV.y) * 900) - P;
// --- How thick the smoke is: thin wisps that rise, widen, lean with the wind and fade.
struct FSmoke
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p), f = frac(p);
		f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + 1), f.x), f.y);
	}
	float Layers(float2 p) { return 0.55 * Noise(p) + 0.3 * Noise(p * 2.1 + 5) + 0.15 * Noise(p * 4.3 + 9); }
};
FSmoke Smoke;
float y = 1 - UV.y;
float t = T * 0.22 + Near * 0.05;
float x = (UV.x - 0.5) * 2 - 0.7 * y * y - 0.1 * y + 0.25 * (Smoke.Noise(float2(y * 2.5 - t, Near)) - 0.5) * y;
float width = 0.04 + 0.4 * y;
float puffs = Smoke.Layers(float2(x / width * 1.6 + Near, y * 7.0 - t * 3.0)) * (0.6 + 0.8 * Smoke.Noise(float2(Near * 3, y * 2.2 - t * 1.4)));
float column = smoothstep(width, width * 0.25, abs(x));
float thick = column * smoothstep(0.4, 0.9, puffs + 0.3 * (1 - y)) * smoothstep(0, 0.03, y) * pow(1 - y, 2.2);
return saturate(thick * 0.3);
