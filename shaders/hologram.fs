#version 330
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 holoColor;
uniform float time;
uniform float interactBoost;
uniform float clipY;
uniform int layerType;
uniform int hasTexture;

out vec4 finalColor;

vec3 ACESFilm(vec3 x) {
    float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float noise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(
        mix(mix(hash31(i + vec3(0,0,0)), hash31(i + vec3(1,0,0)), f.x),
            mix(hash31(i + vec3(0,1,0)), hash31(i + vec3(1,1,0)), f.x), f.y),
        mix(mix(hash31(i + vec3(0,0,1)), hash31(i + vec3(1,0,1)), f.x),
            mix(hash31(i + vec3(0,1,1)), hash31(i + vec3(1,1,1)), f.x), f.y),
        f.z
    );
}

float fbm(vec3 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) {
        v += a * noise3D(p);
        p = p * 2.07 + vec3(11.3, 7.1, 4.7);
        a *= 0.5;
    }
    return v;
}

float vascularWeb(vec3 p) {
    float n1 = abs(noise3D(p * 12.0) - 0.5) * 2.0;
    float n2 = abs(noise3D(p * 28.0 + vec3(3.7)) - 0.5) * 2.0;
    float n3 = abs(noise3D(p * 62.0 + vec3(9.1)) - 0.5) * 2.0;
    return clamp(pow(1.0 - n1, 7.0) * 1.2 + pow(1.0 - n2, 8.0) * 0.8 + pow(1.0 - n3, 9.0) * 0.4, 0.0, 1.0);
}

void main() {
    if (fragPosition.y > clipY) discard;

    vec3 geomN = normalize(cross(dFdx(fragPosition), dFdy(fragPosition)));
    vec3 N = (length(fragNormal) > 0.1) ? normalize(fragNormal) : geomN;
    if (!gl_FrontFacing) N = -N;

    float coarseTex = fbm(fragPosition * 9.0);
    float fineTex   = fbm(fragPosition * 34.0);
    float microBump = noise3D(fragPosition * 110.0);
    float vessels   = vascularWeb(fragPosition);

    // High-frequency normal bump for real organic wet membrane
    vec3 bumpN = normalize(N + vec3(fineTex - 0.5, microBump - 0.5, vessels * 0.6 - 0.2) * 0.22);

    vec3 V = normalize(viewPos - fragPosition);
    vec3 L_key  = normalize(vec3(0.55, 0.80, 0.75));
    vec3 L_fill = normalize(vec3(-0.75, -0.35, 0.35));
    vec3 L_rim  = normalize(vec3(-0.20, 0.30, -0.92));

    float NdotV = max(dot(bumpN, V), 0.0);
    // Dramatic surgical spotlight falloff (deep realistic shadows, no flat plastic ambient)
    float diffKey  = pow(max(dot(bumpN, L_key), 0.0), 1.35);
    float diffFill = max(dot(bumpN, L_fill), 0.0) * 0.16;

    // Strong crevice & fold ambient occlusion
    float dN = length(fwidth(N));
    float creviceAO = clamp(1.0 - dN * 2.4, 0.12, 1.0);
    float viewAO    = clamp(pow(NdotV, 0.65) * 0.85 + 0.15, 0.14, 1.0);
    float ao = creviceAO * viewAO;

    float fresnel = pow(1.0 - NdotV, 3.8);

    // Sharp wet serous fluid glints
    vec3 H_key = normalize(L_key + V);
    float wetBroad = pow(max(dot(bumpN, H_key), 0.0), 32.0) * 0.22;
    float wetSharp = pow(max(dot(bumpN, H_key), 0.0), 220.0) * 1.35;

    // Deep blood subsurface scattering only at grazing/backlit edges
    float sss = pow(1.0 - NdotV, 2.6) * (0.35 + 0.65 * max(dot(bumpN, L_rim), 0.0));
    float cutEdge = smoothstep(0.012, 0.0, abs(fragPosition.y - clipY));

    if (layerType == 2) {
        // Clip out stray detached right-side fiber artifact in brain.glb
        if (fragPosition.x > 0.22 && fragPosition.y < -0.05 && dN > 0.35) discard;

        // MULTI-TONE REALISTIC HUMAN BRAIN (Ivory-tan gyri + deep hemorrhagic sulci + blue/red pial vessels)
        float foldDepth = clamp(creviceAO * 0.72 + viewAO * 0.28, 0.0, 1.0);
        vec3 deepSulcus  = vec3(0.16, 0.025, 0.045); // Dark blood-rich cortical groove
        vec3 midCortex   = vec3(0.58, 0.36, 0.33);   // Grey-matter warm rose-tan
        vec3 crownGyrus  = vec3(0.84, 0.68, 0.60);   // Moist outer cortical ridge

        vec3 brainAlbedo = mix(deepSulcus, midCortex, smoothstep(0.18, 0.52, foldDepth));
        brainAlbedo = mix(brainAlbedo, crownGyrus, smoothstep(0.52, 0.88, foldDepth));
        brainAlbedo *= (0.82 + 0.36 * coarseTex);

        // Distinct arterial red and venous blue micro-vessels across the pia mater
        float veinOrArtery = smoothstep(0.42, 0.58, noise3D(fragPosition * 15.0));
        vec3 vesselTint = mix(vec3(0.55, 0.03, 0.04), vec3(0.08, 0.14, 0.42), veinOrArtery);
        brainAlbedo = mix(brainAlbedo, vesselTint, vessels * 0.72);

        vec3 litColor = brainAlbedo * ao * (vec3(0.06, 0.05, 0.06) + vec3(1.05, 0.98, 0.92) * diffKey + vec3(0.55, 0.68, 0.85) * diffFill)
                      + vec3(0.65, 0.14, 0.12) * sss * 0.35
                      + vec3(1.0, 0.98, 0.95) * (wetSharp + wetBroad)
                      + vec3(0.25, 0.72, 0.92) * fresnel * 0.28;

        litColor = ACESFilm(litColor * 1.18);
        litColor = pow(litColor, vec3(1.0 / 2.2));
        finalColor = vec4(litColor + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, 1.0);

    } else if (layerType == 0 || layerType == 1 || layerType == 4) {
        // MULTI-TONE REALISTIC HUMAN HEART (Dark striated myocardium + yellow epicardial fat + blue/red great vessels)
        float striation = sin(fragPosition.y * 85.0 + fineTex * 12.0) * 0.5 + 0.5;
        vec3 darkMuscle = mix(vec3(0.18, 0.018, 0.024), vec3(0.42, 0.045, 0.052), striation * 0.6 + coarseTex * 0.4);
        vec3 epicardialFat = vec3(0.78, 0.56, 0.20); // Realistic yellow cardiac fat deposits

        // Great vessels anatomical color separation (upper region: vena cava/pulmonary blue vs aorta red)
        float upperVesselMask = smoothstep(0.04, 0.32, fragPosition.y);
        float venousRegion = smoothstep(-0.08, 0.12, -fragPosition.x + sin(fragPosition.y * 9.0) * 0.04) * upperVesselMask;
        float arterialRegion = (1.0 - venousRegion) * upperVesselMask;

        // Fat follows coronary grooves & upper base
        float fatGroove = smoothstep(0.54, 0.76, coarseTex) * (1.0 - upperVesselMask * 0.6);
        vec3 heartAlbedo = mix(darkMuscle, epicardialFat, fatGroove * 0.75);
        heartAlbedo = mix(heartAlbedo, vec3(0.62, 0.07, 0.06), arterialRegion * 0.85);
        heartAlbedo = mix(heartAlbedo, vec3(0.09, 0.14, 0.38), venousRegion * 0.88);

        // Coronary arteries & veins branching over the heart muscle
        vec3 coronaryColor = mix(vec3(0.75, 0.05, 0.05), vec3(0.08, 0.15, 0.48), smoothstep(0.45, 0.60, fineTex));
        heartAlbedo = mix(heartAlbedo, coronaryColor, vessels * 0.78);

        vec3 litColor = heartAlbedo * ao * (vec3(0.05, 0.03, 0.03) + vec3(1.08, 0.98, 0.92) * diffKey + vec3(0.55, 0.68, 0.85) * diffFill)
                      + vec3(0.75, 0.08, 0.05) * sss * 0.48
                      + vec3(1.0, 0.98, 0.95) * (wetSharp + wetBroad)
                      + vec3(0.85, 0.22, 0.18) * fresnel * 0.20;

        litColor = ACESFilm(litColor * 1.22);
        litColor = pow(litColor, vec3(1.0 / 2.2));
        finalColor = vec4(litColor + vec3(1.0, 0.85, 0.35) * cutEdge * 1.4, 1.0);

    } else {
        float scanline = 0.88 + 0.12 * sin(fragPosition.y * 120.0 - time * 5.0);
        vec3 baseGlow = holoColor * (0.28 + diffKey * 0.55 + fresnel * 1.35 + interactBoost * 0.45)
                      + vec3(0.95, 0.98, 1.0) * (wetSharp * 0.65 + wetBroad * 0.25);
        float alpha = clamp((0.22 + fresnel * 0.75) * scanline, 0.18, 0.96);
        finalColor = vec4(baseGlow, alpha);
    }
}
