Snowflakes: three pieces of one material, split at the marks. Distances are in cm.
// --- Moves each flake to its place around the camera, C, and turns it to face the view.
float2 corner = UV - 0.5;
float3 home = round(P - float3(corner.x, 0, -corner.y));
float3 luck = frac(sin(float3(dot(home, float3(12.99, 78.23, 37.72)), dot(home, float3(39.35, 11.14, 83.16)), dot(home, float3(73.16, 52.24, 9.15)))) * 43758.5453);
float3 box = float3(1800, 1800, 1000) * Spread;
float3 place = home * Spread + Drift * lerp(0.75, 1.25, luck.x);
place.xy += 14 * sin(T * (0.6 + luck.xy) + luck.yz * 6.28);
place = C + (frac((place - C) / box + 0.5) - 0.5) * box;
float size = Size * lerp(0.35, 1.1, luck.y * luck.y) * (luck.z < Snow * lerp(0.4, 1, Snow));
// Smaller than a pixel would flicker, so far flakes keep a pixel and turn fainter instead.
size *= max(1, distance(place, C) / (Size * 900));
return place + (ResolvedView.ViewRight * corner.x - ResolvedView.ViewUp * corner.y) * size - P;
// --- Light on a flake: cool night light and the warm lamp at the cabin. In nits.
float3 away = (P - Lamp) / 100;
return float3(0.050, 0.058, 0.066) * Brightness + float3(1, 0.5, 0.17) * 0.8 / (dot(away, away) + 0.4);
// --- Opacity: a soft dot that fades far away, at sea level, inside the cabin and behind things.
float far = distance(P, C);
float dot2 = saturate(1 - 2 * length(UV - 0.5));
float faint = min(1, Size * 900 / max(far, 1));
float edge = 1 - smoothstep(600 * Spread, 880 * Spread, far);
float close = smoothstep(40, 160, far);
float outdoors = any(abs(P - Room) > RoomHalf);
return smoothstep(0, 1, dot2) * faint * edge * close * outdoors * (P.z > 0) * saturate((Depth - far) / 15 + 0.5);
