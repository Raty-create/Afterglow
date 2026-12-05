#version 330 core

#include "scene/inputs.glsl"

#include "scene/material_sampling.glsl"

#include "scene/decals.glsl"

#include "scene/weathering.glsl"

#include "scene/surface_selection.glsl"

#include "scene/lighting.glsl"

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
    if (uLightOn == 1) {
        vec3 toLight = uLightPos - vWorldPos;
        float distance = length(toLight);
        vec3 light = toLight / max(distance, 0.0001);
        float attenuation = clamp(1.0 - distance / max(uLightRange, 0.0001), 0.0, 1.0);
        float cone = smoothstep(uBeamOuterCos, uBeamInnerCos, dot(-light, normalize(uLightDir)));
        float strength = attenuation * attenuation * cone * uLightIntensity;
        result = shadeLight(surface, light, view, strength, uLightColor);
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
        result += shadeLight(surface, light, view, strength, ceilingLightColor(i));
    }

    // SurfaceKind의 발광 확산판은 조명 배열과 같은 순서로 이어진다.
    int index = vSurfaceKind - uFirstCeilingLightKind;
    if (index >= 0 && index < uCeilingLightPower.length()) {
        vec3 diffuserTint = uUseLevelTextures == 1 ? mix(vec3(1.0), surface.color, 0.70) : vec3(1.0);
        result += ceilingLightColor(index) * ceilingLightPower(index) * 1.30 * diffuserTint;
    }

    if (uTitleAfterglowPower > 0.0) {
        vec3 toGlow = uTitleAfterglowPos - vWorldPos;
        float distanceToGlow = length(toGlow);
        vec3 direction = toGlow / max(distanceToGlow, 0.0001);
        float falloff = 1.0 - smoothstep(0.25, 3.2, distanceToGlow);

        result += shadeLight(surface, direction, view, uTitleAfterglowPower * falloff * falloff, vec3(0.60, 0.78, 0.72));
    }

    fragColor = vec4(result, 1.0);
}
