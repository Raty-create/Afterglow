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
uniform int uMonsterMaterialLayer, uFirstMonsterMaterialLayer;
uniform int uFirstFurnitureKind, uFurnitureMaterialCount;
uniform int uLargeSurfaceKinds[12];
uniform int uKitchenCounterFrontKind;
uniform int uConnectorFloorKind;
uniform int uLobbyBalconyFloorKind;
uniform int uFirstLeverMaterialKind;
uniform int uFirstBatteryMaterialKind;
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
uniform vec3 uTitleAfterglowPos;
uniform float uTitleAfterglowPower;

const float /*KA = 1.0f,*/ KS = 0.5f, SHININESS = 64.0f;

struct Surface {
    vec3 color;
    vec3 normal;
    float occlusion;
    float roughness;
    float metalness;
};
