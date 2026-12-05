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
