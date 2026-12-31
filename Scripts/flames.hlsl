Fire: four pieces, split at the marks. Fire is the middle of the ground under it, in cm; Burn is how big it burns, 0 out to 1.
// --- Stands a square of flame up and turns it to face the player.
float2 away = normalize(C.xy - Fire.xy);
float2 side = float2(-away.y, away.x);
float grow = lerp(0.2, 1, Burn) * (Burn > 0.001);
return Fire + float3(side * (UV.x - 0.5) * 130 * grow + away * Near, (1 - UV.y) * 150 * grow + 4) - P;
// --- Light of the flames, in nits.
struct FFlames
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
FFlames Flames;
float2 p = float2((UV.x - 0.5) * 2, 1 - UV.y);
float t = T * 1.15 + Near * 3.7;
float sway = Flames.Layers(float2(p.x * 1.3 + Near, p.y * 1.4 - t * 1.3)) - 0.5;
float lick = Flames.Layers(float2(p.x * 3.4 + Near * 2, p.y * 2.2 - t * 2.4));
float x = abs(p.x + sway * 0.9 * p.y);
float height = 0.72 + 0.35 * (Flames.Noise(float2(t * 0.9, Near)) - 0.5);
float body = 0.46 * sqrt(saturate(1 - p.y / height)) * smoothstep(-0.05, 0.16, p.y) - x;
float fire = saturate(body * 4.5 + (lick - 0.56) * (1.4 + 4.2 * p.y));
fire *= smoothstep(0, 0.05, p.y) * smoothstep(1, 0.8, x) * smoothstep(0.98, 0.8, p.y);
return (float3(1, 0.20, 0.025) * fire + float3(1, 0.52, 0.14) * pow(fire, 3) * 0.9) * 0.16 * saturate(Burn * 3);
// --- Moves a spark up from the fire. Each one has its own luck and its own life.
float2 corner = UV - 0.5;
float id = round((P.x - Fire.x) / 2);
float3 luck = frac(sin(float3(id * 12.99, id * 78.23, id * 37.72) + 1) * 43758.5453);
float age = T * (0.22 + 0.25 * luck.x) + luck.y;
float turn = floor(age);
float life = frac(age);
float3 again = frac(sin(float3(turn * 7.13 + id, turn * 3.71 + id * 2, turn * 5.37 + id * 3)) * 43758.5453);
float3 place = Fire + float3((again.xy - 0.5) * 40, 30 + life * (120 + 190 * again.z));
place.xy += (24 * sin(life * (4 + 5 * luck.xy) + again.yz * 6.28) + float2(18, 34)) * life;
float size = 1.5 * (1 - life) * (again.z < 0.55) * (again.x < Burn * 1.4 - 0.3) * max(1, distance(place, C) / 900);
return place + (ResolvedView.ViewRight * corner.x - ResolvedView.ViewUp * corner.y) * size - P;
// --- Glowing ash under the logs.
float2 q = (P.xy - Fire.xy) / 9;
float ash = sin(q.x * 1.7 + sin(q.y * 2.1)) * sin(q.y * 1.9 + sin(q.x * 1.3 + T * 0.4));
float breath = 0.7 + 0.3 * sin(T * 1.7 + q.x + q.y * 0.7);
return float3(1, 0.17, 0.02) * 0.5 * saturate(ash + 0.35) * breath * smoothstep(38, 8, distance(P.xy, Fire.xy)) * saturate(Burn * 2.5);
