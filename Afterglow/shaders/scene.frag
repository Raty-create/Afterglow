#version 330 core

// 랜턴은 스포트라이트다. 밝기 단계가 그대로 광량과 도달 거리(uLightRange)가 된다.

in vec3 vWorldPos;
in vec3 vColor;
in vec3 vNormal;
flat in int vSurfaceKind;
in vec2 vFaceUv;

out vec4 fragColor;

uniform int uUnlit;
uniform int uLightOn;
uniform int uUseLevelTextures;
uniform int uFirstFurnitureKind, uFurnitureMaterialCount;
uniform int uLargeSurfaceKinds[12];
uniform int uKitchenCounterFrontKind;
uniform int uConnectorFloorKind;
uniform int uLobbyBalconyFloorKind;
uniform int uFirstLeverMaterialKind;
uniform int uFirstCeilingLightKind, uCeilingFixtureDiffuserKind;
uniform mat4 model;
uniform float uDeskWorktopLayer;
uniform sampler2DArray uMaterialColor, uMaterialNormal, uMaterialSurface;
uniform sampler2DArray uDecalColorOpacity, uDecalNormal, uDecalSurface;
uniform vec4 uFloorDecalRects[23];       // 중심 XZ, 크기 XZ
uniform vec4 uFloorDecalTransforms[23]; // cos, sin, 불투명도, 텍스처 레이어
uniform vec4 uCeilingDecalRects[12];
uniform vec4 uCeilingDecalTransforms[12];
uniform vec4 uWallDecalRects[19];       // 중심 ZY, 가로, 세로
uniform vec3 uWallDecalSettings[19];    // 벽 X, 불투명도, 텍스처 레이어
uniform vec4 uStartRoomFloorRects[7];
uniform vec4 uStartRoomFloorTransforms[7];
uniform vec4 uStartRoomCeilingRects[7];
uniform vec4 uStartRoomCeilingTransforms[7];
uniform vec3 uStartRoomWallCenters[11];
uniform vec4 uStartRoomWallSettings[11]; // 크기, 불투명도, 텍스처 레이어
struct RoomBounds {
    vec3 minCorner;
    vec3 maxCorner;
};
uniform RoomBounds uResearchCorridors[2];
struct TexturedRoom {
    RoomBounds bounds;
    float floorLayer;
};
uniform TexturedRoom uTexturedRooms[15];
struct RoomDecal {
    vec4 center;
    vec4 shape;     // 크기, cos, sin
    vec4 settings;  // 불투명도, 텍스처 레이어, 벽 노멀 XZ
};
struct RoomWeather {
    ivec4 range;  // 바닥 시작, 천장 시작, 끝
    vec4 heights; // 바닥과 천장 Y
};
layout(std140) uniform RoomDecalBlock {
    ivec4 uRoomDecalRanges[16]; // 바닥, 천장, 벽, 끝. 마지막 방은 연결로다.
    RoomDecal uRoomDecals[128];
    RoomWeather uRoomWeather[17]; // 연결로 다음 항목은 로비 2층 통로
    vec4 uWallSeams[256];          // 각 벽 접합선의 두 XZ 끝점
};
uniform float uCorridorWallInset;
struct CeilingLight {
    vec3 position;
    RoomBounds bounds;
    RoomBounds extension;
};
uniform CeilingLight uCeilingLights[8];
uniform float uCeilingLightPower[8];
uniform int uStartRoomLightIndex;
uniform int uFlickerLightsOn;
uniform vec3 uLightPos, uLightDir, uLightColor, uEyePos;
uniform float uLightRange;       // 빛이 닿는 거리(m)
uniform float uLightIntensity;   // 0.0 ~ 1.0 (랜턴 밝기)
uniform float uBeamOuterCos, uBeamInnerCos;
uniform float uMinLightStrength; // 괴물 렌더링 중에만 양수

const float /*KA = 1.0f,*/ KS = 0.5f, SHININESS = 64.0f;

struct Surface {
    vec3 color;
    vec3 normal;
    float occlusion;
    float roughness;
    float metalness;
};

Surface sampleMaterialUv(float layer, mat3 tangentToWorld, vec2 uv, vec2 uvDx, vec2 uvDy, vec2 reliefUv, bool singleFace) {
    if (singleFace)
        uv = clamp(uv, vec2(0.005), vec2(0.995));
    if (uUnlit == 1)
        return Surface(textureGrad(uMaterialColor, vec3(uv, layer), uvDx, uvDy).rgb, tangentToWorld[2], 1.0, -1.0, 0.0);

    // R: AO, G: 거칠기, B: 높이, A: 금속성. 높이는 표면 UV에만 작은 시차를 준다.
    vec3 eye = transpose(tangentToWorld) * normalize(uEyePos - vWorldPos);
    float height = textureGrad(uMaterialSurface, vec3(uv, layer), uvDx, uvDy).b;
    uv -= eye.xy * reliefUv * ((1.0 - height) / max(eye.z, 0.25));
    if (singleFace)
        uv = clamp(uv, vec2(0.005), vec2(0.995));

    vec3 texCoord = vec3(uv, layer);
    vec4 data = textureGrad(uMaterialSurface, texCoord, uvDx, uvDy);
    vec3 normal = textureGrad(uMaterialNormal, texCoord, uvDx, uvDy).xyz * 2.0 - 1.0;
    return Surface(textureGrad(uMaterialColor, texCoord, uvDx, uvDy).rgb,
        normalize(tangentToWorld * normal), data.r, data.g, data.a);
}

Surface sampleMaterial(float layer,
    mat3 tangentToWorld, vec2 repeatMeters, float reliefMeters, vec3 uvPosition, vec3 dx, vec3 dy) {
    // PNG의 첫 행은 위쪽이다. UV는 뒤집되 NormalGL의 Y축 방향은 유지한다.
    mat3 worldToTangent = transpose(tangentToWorld);
    vec2 uvScale = vec2(1.0, -1.0) / repeatMeters;
    return sampleMaterialUv(layer, tangentToWorld, (worldToTangent * uvPosition).xy * uvScale,
        (worldToTangent * dx).xy * uvScale, (worldToTangent * dy).xy * uvScale, uvScale * reliefMeters, false);
}

Surface applyDecal(Surface surface, vec2 uv, vec2 uvDx, vec2 uvDy, vec2 size, mat3 basis, vec2 opacityAndLayer) {
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
        return surface;

    float opacity = opacityAndLayer.x;
    float layer = opacityAndLayer.y;
    if (uUnlit == 0) {
        vec3 eye = transpose(basis) * normalize(uEyePos - vWorldPos);
        float height = textureGrad(uDecalSurface, vec3(uv, layer), uvDx, uvDy).b * 0.004;
        uv += vec2(eye.x, -eye.y) * height / (size * max(eye.z, 0.25));
    }

    vec3 texCoord = vec3(uv, layer);
    vec4 decal = textureGrad(uDecalColorOpacity, texCoord, uvDx, uvDy);
    float alpha = decal.a * opacity;
    if (alpha <= 0.0)
        return surface;

    // PNG의 RGB에 알파가 미리 곱해져 있다. 표면 재질에 합성한 뒤 조명을 계산한다.
    surface.color = surface.color * (1.0 - alpha) + decal.rgb * opacity;
    if (uUnlit == 0) {
        vec3 data = textureGrad(uDecalSurface, texCoord, uvDx, uvDy).rgb;
        vec3 decalNormal = textureGrad(uDecalNormal, texCoord, uvDx, uvDy).xyz * 2.0 - 1.0;
        surface.normal = normalize(mix(surface.normal, basis * decalNormal, alpha));
        surface.occlusion = mix(surface.occlusion, data.r, alpha);
        surface.roughness = mix(surface.roughness, data.g, alpha);
    }
    return surface;
}

Surface applyHorizontalDecal(Surface surface, vec4 rect, vec4 transform, float normalY, vec3 dx, vec3 dy) {
    float c = transform.x;
    float s = transform.y;
    mat2 worldToDecal = mat2(c, -s, s, c);
    vec2 scale = vec2(1.0, normalY) / rect.zw;
    vec2 uv = (worldToDecal * (vWorldPos.xz - rect.xy)) * scale + 0.5;
    vec2 uvDx = (worldToDecal * dx.xz) * scale;
    vec2 uvDy = (worldToDecal * dy.xz) * scale;
    mat3 basis = mat3(vec3(c, 0.0, s), vec3(s, 0.0, -c) * normalY, vec3(0.0, normalY, 0.0));
    return applyDecal(surface, uv, uvDx, uvDy, rect.zw, basis, transform.zw);
}

Surface applyFloorDecals(Surface surface, vec3 dx, vec3 dy) {
    for (int i = 0; i < uFloorDecalRects.length(); ++i)
        surface = applyHorizontalDecal(surface, uFloorDecalRects[i], uFloorDecalTransforms[i], 1.0, dx, dy);
    return surface;
}

Surface applyCeilingDecals(Surface surface, vec3 dx, vec3 dy) {
    for (int i = 0; i < uCeilingDecalRects.length(); ++i)
        surface = applyHorizontalDecal(surface, uCeilingDecalRects[i], uCeilingDecalTransforms[i], -1.0, dx, dy);
    return surface;
}

Surface applyWallDecals(Surface surface, mat3 basis, vec3 dx, vec3 dy) {
    // 이미지는 위에서 아래로 저장되어 있으므로 월드 Y를 뒤집는다.
    vec2 orientation = vec2(basis[0].z, -1.0);
    for (int i = 0; i < uWallDecalRects.length(); ++i) {
        vec3 settings = uWallDecalSettings[i];
        if (abs(vWorldPos.x - settings.x) >= 0.001)
            continue;

        vec4 rect = uWallDecalRects[i];
        vec2 scale = orientation / rect.zw;
        vec2 uv = (vWorldPos.zy - rect.xy) * scale + 0.5;
        surface = applyDecal(surface, uv, dx.zy * scale, dy.zy * scale, rect.zw, basis, settings.yz);
    }
    return surface;
}

Surface applyStartRoomWallDecals(Surface surface, mat3 basis, vec3 dx, vec3 dy, vec3 position, mat3 projectionBasis) {
    mat3 worldToWall = transpose(basis);
    mat3 worldToDecal = transpose(projectionBasis);
    vec3 localDx = worldToWall * dx;
    vec3 localDy = worldToWall * dy;
    for (int i = 0; i < uStartRoomWallCenters.length(); ++i) {
        vec3 local = worldToDecal * (position - uStartRoomWallCenters[i]);
        if (abs(local.z) >= 0.001)
            continue;

        vec4 settings = uStartRoomWallSettings[i];
        vec2 scale = vec2(1.0, -1.0) / settings.xy;
        vec2 uv = local.xy * scale + 0.5;
        surface = applyDecal(surface, uv, localDx.xy * scale, localDy.xy * scale, settings.xy, basis, settings.zw);
    }
    return surface;
}

Surface applyRoomHorizontalDecals(Surface surface, int roomIndex, float normalY, vec3 dx, vec3 dy) {
    ivec4 range = uRoomDecalRanges[roomIndex];
    int face = normalY > 0.0 ? 0 : 1;
    for (int i = range[face]; i < range[face + 1]; ++i) {
        RoomDecal decal = uRoomDecals[i];
        if (abs(vWorldPos.y - decal.center.y) >= 0.001)
            continue;

        surface = applyHorizontalDecal(surface, vec4(decal.center.xz, decal.shape.xy),
            vec4(decal.shape.zw, decal.settings.xy), normalY, dx, dy);
    }
    return surface;
}

Surface applyRoomWallDecals(Surface surface, int roomIndex, mat3 basis, vec3 dx, vec3 dy) {
    ivec4 range = uRoomDecalRanges[roomIndex];
    mat3 worldToWall = transpose(basis);
    vec3 localDx = worldToWall * dx;
    vec3 localDy = worldToWall * dy;
    for (int i = range.z; i < range.w; ++i) {
        RoomDecal decal = uRoomDecals[i];
        if (dot(basis[2].xz, decal.settings.zw) < 0.99)
            continue;

        vec3 local = worldToWall * (vWorldPos - decal.center.xyz);
        if (abs(local.z) >= 0.001)
            continue;

        vec2 scale = vec2(1.0, -1.0) / decal.shape.xy;
        vec2 uv = local.xy * scale + 0.5;
        surface = applyDecal(surface, uv, localDx.xy * scale, localDy.xy * scale, decal.shape.xy, basis, decal.settings.xy);
    }
    return surface;
}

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

    const int lobby = uTexturedRooms.length() - 1;
    const int balcony = uTexturedRooms.length() + 1;
    float balconyHeight = uRoomWeather[balcony].heights.x;
    if (roomIndex == lobby && y >= balconyHeight && y < balconyHeight + 0.85) {
        float balconyJoint = roomWallJointDistance(vWorldPos.xz, balcony, false);
        distance = min(distance, length(vec2(balconyJoint, y - balconyHeight)));
    }
    return blendWallJointDirt(surface, distance, severity);
}

Surface getSurface(vec3 normal) {
    Surface fallback = Surface(vColor, normal, 1.0, -1.0, 0.0);
    if (uUseLevelTextures == 0)
        return fallback;

    const float tolerance = 0.001;
    const vec2 wallRepeatMeters = vec2(3.0);
    const vec2 floorRepeatMeters = vec2(2.0);
    const float corridorReliefMeters = 0.006;
    const float lobbySeverity = 0.78;
    const float connectorSeverity = 0.92;
    vec3 p = vWorldPos;
    vec3 dx = dFdx(p);
    vec3 dy = dFdy(p);
    vec2 faceUvDx = dFdx(vFaceUv);
    vec2 faceUvDy = dFdy(vFaceUv);
    const int baseboardKind = 1;
    const int deskWorktopKind = 2;
    const int deskFrameKind = 3;
    int lightIndex = vSurfaceKind - uFirstCeilingLightKind;
    int materialKind = lightIndex >= 0 && lightIndex < uCeilingLights.length() ? uCeilingFixtureDiffuserKind : vSurfaceKind;
    int furnitureIndex = materialKind - uFirstFurnitureKind;
    bool isFurniture = furnitureIndex >= 0 && furnitureIndex < uFurnitureMaterialCount;
    if (vSurfaceKind == baseboardKind || vSurfaceKind == deskWorktopKind || vSurfaceKind == deskFrameKind || isFurniture) {
        vec3 tangent = abs(normal.y) > 0.99 ? vec3(1.0, 0.0, 0.0) : cross(vec3(0.0, 1.0, 0.0), normal);
        mat3 basis = mat3(tangent, cross(normal, tangent), normal);
        if (vSurfaceKind == deskWorktopKind)
            return sampleMaterial(uDeskWorktopLayer, basis, vec2(1.2), 0.002, p, dx, dy);
        if (vSurfaceKind == deskFrameKind)
            return sampleMaterial(uDeskWorktopLayer + 1.0, basis, vec2(0.65), 0.001, p, dx, dy);
        if (isFurniture) {
            float layer = uDeskWorktopLayer + 2.0 + float(furnitureIndex);
            int connectorSurface = vSurfaceKind - uConnectorFloorKind;
            // ㄱ자 연결로의 두 구간은 월드 좌표를 공유해 접합부에서 무늬가 끊기지 않는다.
            const int connectorRoom = uTexturedRooms.length();
            if (connectorSurface == 0) {
                Surface floor = sampleMaterial(layer, basis, floorRepeatMeters, corridorReliefMeters, p, dx, dy);
                if (normal.y > 0.99) {
                    floor = weatherRoomHorizontal(floor, connectorRoom, 1.0, connectorSeverity, dx, dy);
                    return applyRoomHorizontalDecals(floor, connectorRoom, 1.0, dx, dy);
                }
                return floor;
            }
            if (connectorSurface == 1) {
                // 연결로 벽 박스가 시작방과 공유하는 면을 대표하므로 면 방향에 따라 마감한다.
                RoomBounds startRoom = uTexturedRooms[0].bounds;
                float jambX = uResearchCorridors[0].maxCorner.x;
                float southZ = startRoom.maxCorner.z - uCorridorWallInset;
                float northZ = startRoom.maxCorner.z + uCorridorWallInset;
                bool sharedSpan = p.x >= jambX - tolerance && p.x <= startRoom.maxCorner.x + tolerance;
                bool startFace = sharedSpan && normal.z < -0.99 && abs(p.z - southZ) < tolerance;
                bool linkFace = sharedSpan && normal.z > 0.99 && abs(p.z - northZ) < tolerance;
                bool jambFace = normal.x < -0.99 && abs(p.x - jambX) < tolerance
                    && p.z >= southZ - tolerance && p.z <= northZ + tolerance;
                bool sharedWall = p.y >= startRoom.minCorner.y && p.y <= startRoom.maxCorner.y && (startFace || linkFace || jambFace);
                if (sharedWall) {
                    // 세 면을 한 평면으로 펼쳐 벽 재질과 데칼이 모서리에서 이어지게 한다.
                    float along = startFace ? jambX - p.x : (jambFace ? p.z - southZ : northZ - southZ + p.x - jambX);
                    vec3 projected = vec3(jambX - along, p.y, southZ);
                    mat3 startWallBasis = mat3(vec3(-1.0, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, -1.0));
                    vec3 position = basis * transpose(startWallBasis) * (projected - startRoom.minCorner);
                    float startLayer = uTexturedRooms[0].floorLayer + 1.0;
                    Surface wall = sampleMaterial(startLayer, basis, wallRepeatMeters, corridorReliefMeters, position, dx, dy);
                    vec3 projectedDx = vec3(-dot(dx, tangent), dx.y, 0.0);
                    vec3 projectedDy = vec3(-dot(dy, tangent), dy.y, 0.0);
                    wall = weatherWall(wall, vec2(startRoom.minCorner.y, startRoom.maxCorner.y), startWallBasis[0],
                        0.56, wallJointPattern(projected.xz), projected, projectedDx, projectedDy);
                    if (linkFace) {
                        // 연결로 안쪽으로 갈수록 기존 벽 재질로 돌아간다.
                        float blend = smoothstep(0.02, 0.72, p.x - jambX);
                        Surface linkWall = sampleMaterial(layer, basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
                        linkWall = weatherRoomWall(linkWall, connectorRoom, basis, connectorSeverity, dx, dy);
                        wall.color = mix(wall.color, linkWall.color, blend);
                        wall.normal = normalize(mix(wall.normal, linkWall.normal, blend));
                        wall.occlusion = mix(wall.occlusion, linkWall.occlusion, blend);
                        wall.roughness = mix(wall.roughness, linkWall.roughness, blend);
                        wall.metalness = mix(wall.metalness, linkWall.metalness, blend);
                    }
                    return applyStartRoomWallDecals(wall, basis, dx, dy, projected, startWallBasis);
                }
                Surface wall = sampleMaterial(layer, basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
                if (abs(normal.y) < 0.01)
                    wall = weatherRoomWall(wall, connectorRoom, basis, connectorSeverity, dx, dy);
                return applyRoomWallDecals(wall, connectorRoom, basis, dx, dy);
            }
            if (connectorSurface == 2) {
                Surface ceiling = sampleMaterial(layer, basis, vec2(1.0), 0.003, p, dx, dy);
                if (normal.y < -0.99) {
                    ceiling = weatherRoomHorizontal(ceiling, connectorRoom, -1.0, connectorSeverity, dx, dy);
                    return applyRoomHorizontalDecals(ceiling, connectorRoom, -1.0, dx, dy);
                }
                return ceiling;
            }
            if (vFaceUv.x >= -0.5) {
                vec2 uv = vFaceUv;
                // 조리대 문은 좌우로만 반복하고, 각 문 안에서는 한 장의 정면 재질을 사용한다.
                if (vSurfaceKind == uKitchenCounterFrontKind)
                    uv.x = fract(uv.x);
                return sampleMaterialUv(layer, basis, uv, faceUvDx, faceUvDy, vec2(0.001, -0.001), true);
            }
            int leverPart = vSurfaceKind - uFirstLeverMaterialKind;
            if (leverPart >= 0 && leverPart < 4) {
                // 레버를 움직일 때 문양과 노멀 맵도 손잡이와 함께 회전한다.
                mat3 rotation = mat3(model);
                vec3 localNormal = transpose(rotation) * normal;
                vec3 localTangent = abs(localNormal.y) > 0.99
                    ? vec3(1.0, 0.0, 0.0) : cross(vec3(0.0, 1.0, 0.0), localNormal);
                mat3 partBasis = rotation * mat3(localTangent, cross(localNormal, localTangent), localNormal);
                return sampleMaterial(layer, partBasis, vec2(0.45), 0.001, p - model[3].xyz, dx, dy);
            }
            bool largeSurface = false;
            for (int i = 0; i < uLargeSurfaceKinds.length(); ++i)
                largeSurface = largeSurface || vSurfaceKind == uLargeSurfaceKinds[i];
            Surface furniture = sampleMaterial(layer, basis, vec2(largeSurface ? 1.2 : 0.65), largeSurface ? 0.002 : 0.001, p, dx, dy);
            if (vSurfaceKind == uLobbyBalconyFloorKind && normal.y > 0.99) {
                furniture = weatherRoomHorizontal(furniture, uTexturedRooms.length() + 1, 1.0, lobbySeverity, dx, dy);
                return applyRoomHorizontalDecals(furniture, uTexturedRooms.length() - 1, 1.0, dx, dy);
            }
            return furniture;
        }
        return sampleMaterial(3.0, basis, vec2(0.25), 0.001, p, dx, dy);
    }

    for (int i = 0; i < uResearchCorridors.length(); ++i) {
        RoomBounds corridor = uResearchCorridors[i];
        if (any(lessThan(p, corridor.minCorner - tolerance)) || any(greaterThan(p, corridor.maxCorner + tolerance)))
            continue;

        // 서비스 복도에는 더 짙은 오염이 남아 있다.
        float severity = i == 0 ? 0.89 : 1.0;
        if (normal.y > 0.99 && abs(p.y - corridor.minCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, -1.0), normal);
            Surface floor = sampleMaterial(1.0,
                basis, floorRepeatMeters, corridorReliefMeters, p, dx, dy);
            return applyFloorDecals(weatherFloor(floor, sideWallDistance(p.xz, corridor), severity, 1.0, dx, dy), dx, dy);
        }

        if (normal.y < -0.99 && abs(p.y - corridor.maxCorner.y) < tolerance) {
            // 1m 패널의 가운데를 통로 중심에 맞춰 양쪽 벽의 잘림 폭을 맞춘다.
            float centerX = 0.5 * (corridor.minCorner.x + corridor.maxCorner.x);
            vec3 panelPosition = p - vec3(centerX - 0.5, 0.0, corridor.minCorner.z);
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), normal);
            Surface ceiling = sampleMaterial(2.0,
                basis, vec2(1.0), 0.003, panelPosition, dx, dy);
            return applyCeilingDecals(weatherCeiling(ceiling, sideWallDistance(p.xz, corridor), severity), dx, dy);
        }

        vec2 innerMin = corridor.minCorner.xz + uCorridorWallInset;
        vec2 innerMax = corridor.maxCorner.xz - uCorridorWallInset;
        bool sideWall = (normal.x > 0.99 && abs(p.x - innerMin.x) < tolerance)
            || (normal.x < -0.99 && abs(p.x - innerMax.x) < tolerance);
        bool endWall = (normal.z > 0.99 && abs(p.z - innerMin.y) < tolerance)
            || (normal.z < -0.99 && abs(p.z - innerMax.y) < tolerance);
        // 복도 옆 벽에 뚫린 출입구의 세로 단면은 복도 경계까지 마감한다.
        bool sideJamb = abs(normal.z) > 0.99 && (p.x < innerMin.x - tolerance || p.x > innerMax.x + tolerance);
        if (sideWall || endWall || sideJamb) {
            vec3 up = vec3(0.0, 1.0, 0.0);
            mat3 basis = mat3(cross(up, normal), up, normal);
            Surface wall = sampleMaterial(0.0,
                basis, wallRepeatMeters, corridorReliefMeters, p, dx, dy);
            wall = weatherWall(wall, vec2(corridor.minCorner.y, corridor.maxCorner.y), basis[0], severity, 0.0, p, dx, dy);
            return sideWall ? applyWallDecals(wall, basis, dx, dy) : wall;
        }
    }

    for (int i = 0; i < uTexturedRooms.length(); ++i) {
        RoomBounds room = uTexturedRooms[i].bounds;
        if (any(lessThan(p, room.minCorner - tolerance)) || any(greaterThan(p, room.maxCorner + tolerance)))
            continue;

        // 각 방의 재질 레이어는 바닥, 벽, 천장 순으로 이어진다.
        bool isStartRoom = i == 0;
        // 같은 월드 좌표에서 오염을 샘플링해 바닥·벽·천장의 접합부를 잇는다.
        float seamGrime = isStartRoom ? wallJointPattern(p.xz) : 0.0;
        float severity = i == uTexturedRooms.length() - 1 ? lobbySeverity : 0.86;
        float floorLayer = uTexturedRooms[i].floorLayer;
        vec3 roomPosition = p - room.minCorner;
        if (normal.y > 0.99 && abs(p.y - room.minCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, -1.0), normal);
            Surface floor = sampleMaterial(floorLayer, basis, floorRepeatMeters, corridorReliefMeters, roomPosition, dx, dy);
            if (!isStartRoom) {
                floor = weatherRoomHorizontal(floor, i, 1.0, severity, dx, dy);
                return applyRoomHorizontalDecals(floor, i, 1.0, dx, dy);
            }
            float distance = startRoomWallDistance(p.xz, room) / mix(0.58, 1.45, seamGrime);
            floor = weatherFloor(floor, distance, mix(0.82, 0.92, seamGrime), 1.55, dx, dy);
            for (int decal = 0; decal < uStartRoomFloorRects.length(); ++decal)
                floor = applyHorizontalDecal(floor, uStartRoomFloorRects[decal], uStartRoomFloorTransforms[decal], 1.0, dx, dy);
            return floor;
        }
        if (normal.y < -0.99 && abs(p.y - room.maxCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, 1.0), normal);
            Surface ceiling = sampleMaterial(floorLayer + 2.0, basis, vec2(1.0), 0.003, roomPosition, dx, dy);
            if (!isStartRoom) {
                ceiling = weatherRoomHorizontal(ceiling, i, -1.0, severity, dx, dy);
                return applyRoomHorizontalDecals(ceiling, i, -1.0, dx, dy);
            }
            float distance = startRoomWallDistance(p.xz, room) / mix(0.56, 1.34, seamGrime);
            ceiling = weatherCeiling(ceiling, distance, mix(0.59, 0.70, seamGrime));
            for (int decal = 0; decal < uStartRoomCeilingRects.length(); ++decal)
                ceiling = applyHorizontalDecal(ceiling, uStartRoomCeilingRects[decal], uStartRoomCeilingTransforms[decal], -1.0, dx, dy);
            return ceiling;
        }

        vec2 innerMin = room.minCorner.xz + uCorridorWallInset;
        vec2 innerMax = room.maxCorner.xz - uCorridorWallInset;
        bool xWall = (normal.x > 0.99 && abs(p.x - innerMin.x) < tolerance)
            || (normal.x < -0.99 && abs(p.x - innerMax.x) < tolerance);
        bool zWall = (normal.z > 0.99 && abs(p.z - innerMin.y) < tolerance)
            || (normal.z < -0.99 && abs(p.z - innerMax.y) < tolerance);
        bool jamb = (abs(normal.x) > 0.99 && (p.z < innerMin.y - tolerance || p.z > innerMax.y + tolerance))
            || (abs(normal.z) > 0.99 && (p.x < innerMin.x - tolerance || p.x > innerMax.x + tolerance));
        if (xWall || zWall || jamb) {
            vec3 up = vec3(0.0, 1.0, 0.0);
            mat3 basis = mat3(cross(up, normal), up, normal);
            Surface wall = sampleMaterial(floorLayer + 1.0, basis, wallRepeatMeters, corridorReliefMeters, roomPosition, dx, dy);
            if (isStartRoom) {
                if (!(xWall || zWall))
                    return wall;
                wall = weatherWall(wall, vec2(room.minCorner.y, room.maxCorner.y), basis[0], 0.56, seamGrime, p, dx, dy);
                return applyStartRoomWallDecals(wall, basis, dx, dy, p, basis);
            }
            wall = weatherRoomWall(wall, i, basis, severity, dx, dy);
            return (xWall || zWall) ? applyRoomWallDecals(wall, i, basis, dx, dy) : wall;
        }
    }

    return fallback;
}

vec3 shadeLight(Surface surface, vec3 light, vec3 view, float strength, vec3 lightColor) {
    if (strength <= 0.0)
        return vec3(0.0);

    vec3 halfSum = light + view;
    vec3 halfVector = halfSum / max(length(halfSum), 0.0001);
    float diff = max(dot(surface.normal, light), 0.0) * strength;
    float gloss = 1.0 - clamp(surface.roughness, 0.0, 1.0);
    float shininess = surface.roughness < 0.0 ? SHININESS : mix(8.0, SHININESS, gloss);
    vec3 specularColor = mix(vec3(KS), surface.color, surface.metalness);
    vec3 spec = pow(max(dot(surface.normal, halfVector), 0.0), shininess) * gloss * diff * specularColor;
    float diffuseWeight = mix(1.0, 0.35, surface.metalness) * mix(1.0, surface.occlusion, 0.35);
    return (surface.color * diff * diffuseWeight + spec) * lightColor;
}

float ceilingLightPower(int index) {
    return index == uStartRoomLightIndex || uFlickerLightsOn == 1 ? uCeilingLightPower[index] : 0.0;
}

vec3 ceilingLightColor(int index) {
    if (index == 0)
        return vec3(0.88, 0.98, 1.0);
    if (index == uStartRoomLightIndex)
        return vec3(0.96, 0.94, 0.85);
    return vec3(0.79, 0.94, 0.87);
}

bool insideLightBounds(vec3 p, RoomBounds bounds) {
    return all(greaterThanEqual(p, bounds.minCorner - 0.001))
        && all(lessThanEqual(p, bounds.maxCorner + 0.001));
}

void main() {
    if (uUnlit == 0 && uLightOn == 0 && uFlickerLightsOn == 0
        && !insideLightBounds(vWorldPos, uCeilingLights[uStartRoomLightIndex].bounds)) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    Surface surface = getSurface(normalize(vNormal));
    if (uUnlit == 1) {
        fragColor = vec4(surface.color, 1.0);
        return;
    }

    vec3 view = normalize(uEyePos - vWorldPos);
    vec3 result = vec3(0.0);
    float maxStrength = 0.0;
    if (uLightOn == 1) {
        vec3 toLight = uLightPos - vWorldPos;
        float distance = length(toLight);
        vec3 light = toLight / max(distance, 0.0001);
        float attenuation = clamp(1.0 - distance / max(uLightRange, 0.0001), 0.0, 1.0);
        float cone = smoothstep(uBeamOuterCos, uBeamInnerCos, dot(-light, normalize(uLightDir)));
        maxStrength = attenuation * attenuation * cone * uLightIntensity;
        result = shadeLight(surface, light, view, maxStrength, uLightColor);
    }

    for (int i = 0; i < uCeilingLights.length(); ++i) {
        float power = ceilingLightPower(i);
        if (power <= 0.0)
            continue;

        CeilingLight fixture = uCeilingLights[i];
        // ㄱ자 연결로는 두 구간만 밝히고, 나머지 전등은 해당 방이나 복도 안에서만 빛난다.
        if (!insideLightBounds(vWorldPos, fixture.bounds) && !insideLightBounds(vWorldPos, fixture.extension))
            continue;

        vec3 toLight = fixture.position - vWorldPos;
        float distance = length(toLight);
        vec3 light = toLight / max(distance, 0.0001);
        float range = 1.0 - smoothstep(2.65, 10.0, distance);
        float cone = smoothstep(0.25, 0.70, light.y);
        float strength = power * range * cone / (1.0 + 0.12 * distance * distance);
        maxStrength = max(maxStrength, strength);
        result += shadeLight(surface, light, view, strength, ceilingLightColor(i));
    }

    if (maxStrength < uMinLightStrength)
        discard;

    // SurfaceKind의 발광 확산판은 조명 배열과 같은 순서로 이어진다.
    int index = vSurfaceKind - uFirstCeilingLightKind;
    if (index >= 0 && index < uCeilingLightPower.length()) {
        vec3 diffuserTint = uUseLevelTextures == 1 ? mix(vec3(1.0), surface.color, 0.70) : vec3(1.0);
        result += ceilingLightColor(index) * ceilingLightPower(index) * 1.30 * diffuserTint;
    }
    fragColor = vec4(result, 1.0);
}
