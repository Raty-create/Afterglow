#version 330 core

// 랜턴은 스포트라이트다. 밝기 단계가 그대로 광량과 도달 거리(uLightRange)가 된다.

in vec3 vWorldPos;
in vec3 vColor;
in vec3 vNormal;

out vec4 fragColor;

uniform int uUnlit;
uniform int uLightOn;
uniform int uUseCorridorTextures;
uniform sampler2D uCorridorWallColor, uCorridorWallNormal, uCorridorWallSurface;
uniform sampler2D uCorridorFloorColor, uCorridorFloorNormal, uCorridorFloorSurface;
struct CorridorBounds {
    vec3 minCorner;
    vec3 maxCorner;
};
uniform CorridorBounds uResearchCorridors[2];
uniform float uCorridorWallInset;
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

Surface sampleMaterial(sampler2D colorMap, sampler2D normalMap, sampler2D surfaceMap,
    mat3 tangentToWorld, vec2 repeatMeters, vec3 dx, vec3 dy) {
    // PNG의 첫 행은 위쪽이다. UV는 뒤집되 NormalGL의 Y축 방향은 유지한다.
    mat3 worldToTangent = transpose(tangentToWorld);
    vec2 uvScale = vec2(1.0, -1.0) / repeatMeters;
    vec2 uv = (worldToTangent * vWorldPos).xy * uvScale;
    vec2 uvDx = (worldToTangent * dx).xy * uvScale;
    vec2 uvDy = (worldToTangent * dy).xy * uvScale;
    if (uUnlit == 1)
        return Surface(textureGrad(colorMap, uv, uvDx, uvDy).rgb, tangentToWorld[2], 1.0, -1.0, 0.0);

    // R: AO, G: 거칠기, B: 높이, A: 금속성. 높이는 표면 UV에만 작은 시차를 준다.
    const float reliefMeters = 0.006;
    vec3 eye = worldToTangent * normalize(uEyePos - vWorldPos);
    float height = textureGrad(surfaceMap, uv, uvDx, uvDy).b;
    uv -= eye.xy * uvScale * (reliefMeters * (1.0 - height) / max(eye.z, 0.25));

    vec4 data = textureGrad(surfaceMap, uv, uvDx, uvDy);
    vec3 normal = textureGrad(normalMap, uv, uvDx, uvDy).xyz * 2.0 - 1.0;
    return Surface(textureGrad(colorMap, uv, uvDx, uvDy).rgb,
        normalize(tangentToWorld * normal), data.r, data.g, data.a);
}

Surface getSurface(vec3 normal) {
    Surface fallback = Surface(vColor, normal, 1.0, -1.0, 0.0);
    if (uUseCorridorTextures == 0)
        return fallback;

    const float tolerance = 0.001;
    const vec2 wallRepeatMeters = vec2(3.0);
    const vec2 floorRepeatMeters = vec2(2.0);
    vec3 p = vWorldPos;
    vec3 dx = dFdx(p);
    vec3 dy = dFdy(p);
    for (int i = 0; i < uResearchCorridors.length(); ++i) {
        CorridorBounds corridor = uResearchCorridors[i];
        if (any(lessThan(p, corridor.minCorner - tolerance)) || any(greaterThan(p, corridor.maxCorner + tolerance)))
            continue;

        if (normal.y > 0.99 && abs(p.y - corridor.minCorner.y) < tolerance) {
            mat3 basis = mat3(vec3(1.0, 0.0, 0.0), vec3(0.0, 0.0, -1.0), normal);
            return sampleMaterial(uCorridorFloorColor, uCorridorFloorNormal, uCorridorFloorSurface,
                basis, floorRepeatMeters, dx, dy);
        }

        vec2 innerMin = corridor.minCorner.xz + uCorridorWallInset;
        vec2 innerMax = corridor.maxCorner.xz - uCorridorWallInset;
        bool sideWall = (normal.x > 0.99 && abs(p.x - innerMin.x) < tolerance)
            || (normal.x < -0.99 && abs(p.x - innerMax.x) < tolerance);
        bool endWall = (normal.z > 0.99 && abs(p.z - innerMin.y) < tolerance)
            || (normal.z < -0.99 && abs(p.z - innerMax.y) < tolerance);
        // 벽 두께 안에 있는 출입구의 세로 단면도 복도 경계까지 같은 재질을 쓴다.
        bool jamb = (abs(normal.z) > 0.99 && (p.x < innerMin.x - tolerance || p.x > innerMax.x + tolerance))
            || (abs(normal.x) > 0.99 && (p.z < innerMin.y - tolerance || p.z > innerMax.y + tolerance));
        if (sideWall || endWall || jamb) {
            vec3 up = vec3(0.0, 1.0, 0.0);
            mat3 basis = mat3(cross(up, normal), up, normal);
            return sampleMaterial(uCorridorWallColor, uCorridorWallNormal, uCorridorWallSurface,
                basis, wallRepeatMeters, dx, dy);
        }
    }

    return fallback;
}

// Blinn-Phong
void main() {
	if (uUnlit == 0 && uLightOn == 0) {
		fragColor = vec4(0.0f, 0.0f, 0.0f, 1.0f);
		return;
	}

	Surface surface = getSurface(normalize(vNormal));
	if (uUnlit == 1) {
		fragColor = vec4(surface.color, 1.0f);
		return;
	}

    vec3 toLight = uLightPos - vWorldPos;
    float distance = length(toLight);
    vec3 L = toLight / max(distance, 0.0001);
    vec3 V = normalize(uEyePos - vWorldPos);
    vec3 H = normalize(L + V);
    vec3 N = surface.normal;

	// 거리 감쇠: light_range 밖은 완전히 어둡다.
    float attenuation = clamp(1.0 - distance / max(uLightRange, 0.0001), 0.0, 1.0);
    attenuation *= attenuation;

	// 원뿔 마스크: 랜턴이 비추는 방향에서 벗어나면 어두워진다.
    float cosAngle = dot(-L, normalize(uLightDir));
    float cone = smoothstep(uBeamOuterCos, uBeamInnerCos, cosAngle);
    float strength = attenuation * cone * uLightIntensity;
    if (strength < uMinLightStrength)
        discard;

	float diff = max(dot(N, L), 0.0f) * strength;
	float gloss = 1.0 - clamp(surface.roughness, 0.0, 1.0);
	float shininess = surface.roughness < 0.0 ? SHININESS : mix(8.0, SHININESS, gloss);
	vec3 specularColor = mix(vec3(KS), surface.color, surface.metalness);
	vec3 spec = pow(max(dot(N, H), 0.0f), shininess) * gloss * diff * specularColor;

	// 랜턴 하나로 금속 벽의 윤곽도 읽을 수 있도록 일부 확산광을 남긴다.
	float diffuseWeight = mix(1.0, 0.35, surface.metalness) * mix(1.0, surface.occlusion, 0.35);
	vec3 result = (surface.color * diff * diffuseWeight + spec) * uLightColor;
	fragColor = vec4(result, 1.0);
}
