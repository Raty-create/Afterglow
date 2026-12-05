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
