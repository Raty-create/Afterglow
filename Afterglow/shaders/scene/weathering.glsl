float grimeHash(vec2 cell) {
    vec3 p = fract(vec3(cell.xyx) * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float grimeNoise(vec2 p) {
    vec2 cell = floor(p);
    vec2 f = fract(p);
    vec2 blend = f * f * (3.0 - 2.0 * f);
    float south = mix(grimeHash(cell), grimeHash(cell + vec2(1.0, 0.0)), blend.x);
    float north = mix(grimeHash(cell + vec2(0.0, 1.0)), grimeHash(cell + 1.0), blend.x);
    return mix(south, north, blend.y);
}

float grimeMottle(vec2 p) {
    return 0.61 * grimeNoise(p) + 0.27 * grimeNoise(p * 2.19 + 17.0)
        + 0.12 * grimeNoise(p * 5.08 + 41.0);
}

float grimeGrain(vec2 p, vec2 dx, vec2 dy) {
    float footprint = max(length(dx), length(dy));
    return grimeNoise(p) * (1.0 - smoothstep(0.4, 1.4, footprint));
}

float sideWallDistance(vec2 p, RoomBounds room) {
    return min(p.x - room.minCorner.x, room.maxCorner.x - p.x) - uCorridorWallInset;
}

float startRoomWallDistance(vec2 p, RoomBounds room) {
    float westOrEast = sideWallDistance(p, room);
    float south = p.y - room.minCorner.z - uCorridorWallInset;
    // 북쪽은 주 복도 폭만큼 열려 있어 출입구 가운데에는 벽 가장자리 때가 쌓이지 않는다.
    RoomBounds hall = uResearchCorridors[0];
    float insideOpening = max(0.0, min(p.x - hall.minCorner.x, hall.maxCorner.x - p.x));
    float north = length(vec2(max(0.0, room.maxCorner.z - uCorridorWallInset - p.y), insideOpening));
    return min(westOrEast, min(south, north));
}

float wallJointPattern(vec2 p) {
    return smoothstep(0.26, 0.73, grimeMottle(p * vec2(1.44, 1.12) + vec2(29.2, 8.7)));
}

Surface weatherFloor(Surface surface, float wallDistance, float severity, float edgeStrength, vec3 dx, vec3 dy) {
    vec2 p = vWorldPos.xz;
    float mottle = grimeMottle(p * vec2(1.30, 0.82) + vec2(14.0, 2.6));
    float wornPatches = smoothstep(0.31, 0.74, mottle);
    float edge = 1.0 - smoothstep(0.01, 0.58, wallDistance);
    float specks = grimeNoise(p * 17.5 + vec2(13.0, 3.0));
    float grain = grimeGrain(p * 72.0 + vec2(7.0, 21.0), dx.xz * 72.0, dy.xz * 72.0);
    float dirt = clamp((0.12 + 0.48 * wornPatches + edge * edgeStrength * (0.24 + 0.20 * mottle)
        + 0.10 * specks + 0.12 * grain * (0.25 + 0.75 * wornPatches)) * severity, 0.0, 0.96);

    surface.color *= mix(vec3(1.0), vec3(0.40, 0.40, 0.29), dirt);
    surface.roughness = mix(surface.roughness, mix(0.38, 0.80, wornPatches), dirt * 0.72);
    return surface;
}

Surface weatherCeiling(Surface surface, float wallDistance, float severity) {
    vec2 p = vWorldPos.xz;
    float edge = 1.0 - smoothstep(0.015, 0.62, wallDistance);
    float mottle = grimeMottle(p * vec2(1.68, 0.58) + vec2(11.0, 37.0));
    float dirt = (0.045 + 0.19 * smoothstep(0.31, 0.77, mottle)
        + edge * (0.16 + 0.32 * mottle)) * severity;
    surface.color *= mix(vec3(1.0), vec3(0.30, 0.36, 0.24), dirt);
    surface.roughness = mix(surface.roughness, 0.86, dirt);
    return surface;
}

Surface weatherWall(Surface surface, vec2 heights, vec3 tangent, float severity, float seamGrime, vec3 p, vec3 dx, vec3 dy) {
    float y = p.y - heights.x;
    float height = heights.y - heights.x;
    float along = dot(p, tangent);
    const vec2 sideScale = vec2(0.43, 0.21);
    float side = dot(p.xz, sideScale);
    float low = 1.0 - smoothstep(0.10, 1.15, y);
    float high = smoothstep(height - 0.65, height, y);
    float mottle = grimeMottle(vec2(along * 0.66 + side, y * 0.78 + 19.0));
    float growth = smoothstep(0.36, 0.79, mottle + 0.14 * low + 0.08 * high);
    // 수평 방향을 더 촘촘히 샘플링해 벽을 타고 내려오는 세로 자국을 만든다.
    float streak = grimeNoise(vec2(along * 10.0 + side, y * 0.56 + 32.5));
    float streaks = smoothstep(0.51, 0.90, streak) * smoothstep(0.28, 0.68, mottle);
    float specks = grimeNoise(vec2(along * 35.0 + side, y * 8.0));
    vec2 grainDx = vec2(dot(dx, tangent) * 96.0 + dot(dx.xz, sideScale), dx.y * 34.0);
    vec2 grainDy = vec2(dot(dy, tangent) * 96.0 + dot(dy.xz, sideScale), dy.y * 34.0);
    float grain = grimeGrain(vec2(along * 96.0 + side, y * 34.0 + 11.0), grainDx, grainDy);
    float dirt = clamp((0.12 + 0.65 * growth + 0.32 * streaks + 0.22 * low
        + 0.08 * high + 0.08 * specks + 0.18 * grain * (0.22 + 0.78 * growth)
        + seamGrime * (0.40 * low + 0.31 * high)) * severity, 0.0, 0.96);

    surface.color *= mix(vec3(1.0), vec3(0.18, 0.23, 0.115), dirt);
    surface.roughness = mix(surface.roughness, 0.87, dirt * 0.78);
    return surface;
}

float roomWallJointDistance(vec2 p, int roomIndex, bool ceiling) {
    ivec4 range = uRoomWeather[roomIndex].range;
    int first = ceiling ? range.y : range.x;
    int last = ceiling ? range.z : range.y;
    float nearestSquared = 1.0;
    for (int i = first; i < last; ++i) {
        vec4 seam = uWallSeams[i];
        vec2 delta = max(max(seam.xy - p, p - seam.zw), vec2(0.0));
        nearestSquared = min(nearestSquared, dot(delta, delta));
    }
    return sqrt(nearestSquared);
}

Surface blendWallJointDirt(Surface surface, float distance, float strength) {
    if (distance >= 0.85)
        return surface;

    // 접합부 양쪽 면에 동일한 월드 좌표 패턴과 색을 사용한다.
    float pattern = wallJointPattern(vWorldPos.xz);
    float band = 1.0 - smoothstep(0.015, mix(0.34, 0.85, pattern), distance);
    float dirt = band * mix(0.22, 0.69, pattern) * strength;
    surface.color *= mix(vec3(1.0), vec3(0.25, 0.29, 0.19), dirt);
    surface.roughness = mix(surface.roughness, 0.89, dirt * 0.75);
    return surface;
}

Surface weatherRoomHorizontal(Surface surface, int roomIndex, float normalY, float severity, vec3 dx, vec3 dy) {
    bool ceiling = normalY < 0.0;
    float distance = roomWallJointDistance(vWorldPos.xz, roomIndex, ceiling);
    if (ceiling)
        surface = weatherCeiling(surface, distance, severity);
    else
        surface = weatherFloor(surface, distance, severity, 1.0, dx, dy);
    return blendWallJointDirt(surface, distance, severity);
}

Surface weatherRoomWall(Surface surface, int roomIndex, mat3 basis, float severity, vec3 dx, vec3 dy) {
    vec2 heights = uRoomWeather[roomIndex].heights.xy;
    surface = weatherWall(surface, heights, basis[0], severity, 0.0, vWorldPos, dx, dy);
    float y = vWorldPos.y;
    float distance = min(abs(y - heights.x), abs(y - heights.y));

    int lobby = uTexturedRooms.length() - 1;
    int balcony = uTexturedRooms.length() + 1;
    float balconyHeight = uRoomWeather[balcony].heights.x;
    if (roomIndex == lobby && y >= balconyHeight && y < balconyHeight + 0.85) {
        float balconyJoint = roomWallJointDistance(vWorldPos.xz, balcony, false);
        distance = min(distance, length(vec2(balconyJoint, y - balconyHeight)));
    }
    return blendWallJointDirt(surface, distance, severity);
}
