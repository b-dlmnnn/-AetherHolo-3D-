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
    for (int i = 0; i < 2; i++) {
        v += a * noise3D(p);
        p = p * 2.07 + vec3(11.3, 7.1, 4.7);
        a *= 0.5;
    }
    return v;
}

float vascularWeb(vec3 p) {
    float n1 = abs(noise3D(p * 16.0) - 0.5) * 2.0;
    float n2 = abs(noise3D(p * 36.0 + vec3(3.7)) - 0.5) * 2.0;
    return clamp(pow(1.0 - n1, 10.0) * 1.3 + pow(1.0 - n2, 11.0) * 0.9, 0.0, 1.0);
}

void main() {
    vec3 geomN = normalize(cross(dFdx(fragPosition), dFdy(fragPosition)));
    vec3 N = (length(fragNormal) > 0.1) ? normalize(fragNormal) : geomN;
    if (!gl_FrontFacing) N = -N;

    float coarseTex = fbm(fragPosition * 10.0);
    float fineTex   = fbm(fragPosition * 38.0);
    float microCell = noise3D(fragPosition * 95.0);
    float vessels   = vascularWeb(fragPosition);

    // Organik hücresel doku pürüzü (Plastik yerine canlı doku hissiyatı)
    vec3 bumpN = normalize(N + vec3(fineTex - 0.5, microCell - 0.5, coarseTex - 0.5) * 0.28);

    vec3 V = normalize(viewPos - fragPosition);
    vec3 L_key  = normalize(vec3(0.55, 0.80, 0.75));
    vec3 L_fill = normalize(vec3(-0.75, -0.35, 0.35));
    vec3 L_rim  = normalize(vec3(-0.20, 0.30, -0.92));

    float NdotV = max(dot(bumpN, V), 0.0);
    float diffKey  = pow(max(dot(bumpN, L_key), 0.0), 1.30);
    float diffFill = max(dot(bumpN, L_fill), 0.0) * 0.22;

    float dN = length(fwidth(N));
    float creviceAO = clamp(1.0 - dN * 2.4, 0.10, 1.0);
    float viewAO    = clamp(pow(NdotV, 0.65) * 0.85 + 0.15, 0.14, 1.0);
    float ao = creviceAO * viewAO;

    float fresnel = pow(1.0 - NdotV, 3.6);
    vec3 H_key = normalize(L_key + V);
    // Islak cerrahi aydınlatma yansıması
    float wetBroad = pow(max(dot(bumpN, H_key), 0.0), 28.0) * 0.26;
    float wetSharp = pow(max(dot(bumpN, H_key), 0.0), 190.0) * 1.35;
    // Kanlı doku altı ışık geçişi (Subsurface Scattering)
    float sss = pow(1.0 - NdotV, 2.2) * (0.45 + 0.55 * max(dot(bumpN, L_rim), 0.0));

    if (layerType == 5) {
        // SİNİR LİFLERİ (DTI Tractography) - Parlayan sinaptik altın & turkuaz lifler
        float pulse = 0.75 + 0.25 * sin(fragPosition.y * 28.0 - time * 5.0);
        vec3 nerveCol = mix(vec3(0.15, 0.85, 0.95), vec3(1.0, 0.65, 0.18), clamp(fragPosition.y * 1.5 + 0.5, 0.0, 1.0));
        vec3 lit = nerveCol * (0.45 + diffKey * 0.75 + fresnel * 0.7) * pulse + vec3(1.0, 0.96, 0.88) * wetSharp * 0.5;
        lit = ACESFilm(lit * 1.18);
        lit = pow(lit, vec3(1.0 / 2.2));
        finalColor = vec4(lit, 1.0);

    } else if (layerType == 2) {
        // BEYİN KORTEKSİ - Yapay boya lekeleri yok; gerçekçi kanlı oluklar + canlı pembe-bej korteks
        if (fragPosition.x > 0.22 && fragPosition.y < -0.05 && dN > 0.35) discard;

        float foldDepth = clamp(creviceAO * 0.75 + viewAO * 0.25, 0.0, 1.0);
        vec3 deepSulcus  = vec3(0.24, 0.025, 0.035); // Derin oluklarda koyu kan kırmızısı
        vec3 midCortex   = vec3(0.66, 0.38, 0.35);   // Canlı korteks dokusu
        vec3 crownGyrus  = vec3(0.86, 0.64, 0.58);   // Üst kıvrım sırtları

        vec3 brainAlbedo = mix(deepSulcus, midCortex, smoothstep(0.16, 0.52, foldDepth));
        brainAlbedo = mix(brainAlbedo, crownGyrus, smoothstep(0.52, 0.88, foldDepth));
        brainAlbedo *= (0.86 + 0.28 * coarseTex);

        // Damarlar sadece derin kıvrım oluklarının (sulcus) içinde ince kılcal olarak görünür
        float inGroove = 1.0 - smoothstep(0.20, 0.55, foldDepth);
        brainAlbedo = mix(brainAlbedo, vec3(0.52, 0.03, 0.04), vessels * inGroove * 0.85);

        vec3 litColor = brainAlbedo * ao * (vec3(0.08, 0.05, 0.06) + vec3(1.06, 0.98, 0.92) * diffKey + vec3(0.58, 0.68, 0.82) * diffFill)
                      + vec3(0.78, 0.14, 0.12) * sss * 0.52
                      + vec3(1.0, 0.98, 0.95) * (wetSharp + wetBroad)
                      + vec3(0.85, 0.28, 0.24) * fresnel * 0.22;

        litColor = ACESFilm(litColor * 1.18);
        litColor = pow(litColor, vec3(1.0 / 2.2));
        finalColor = vec4(litColor, 1.0);

    } else if (hasTexture == 1 && (layerType == 0 || layerType == 1)) {
        vec3 texCol = texture(texture0, fragTexCoord).rgb;
        vec3 litColor = texCol * ao * (vec3(0.14) + vec3(1.05, 0.98, 0.94) * diffKey + vec3(0.60, 0.70, 0.85) * diffFill)
                      + vec3(0.75, 0.12, 0.08) * sss * 0.35
                      + vec3(1.0, 0.98, 0.95) * (wetSharp * 0.7 + wetBroad * 0.3);
        litColor = ACESFilm(litColor * 1.15);
        litColor = pow(litColor, vec3(1.0 / 2.2));
        finalColor = vec4(litColor, 1.0);

    } else if (layerType == 0 || layerType == 1 || layerType == 4) {
        // KALP - Gerçekçi ıslak miyokard dokusu, epikardiyal yağ ve koroner arterler
        float striation = sin(fragPosition.y * 85.0 + fineTex * 12.0) * 0.5 + 0.5;
        vec3 darkMuscle = mix(vec3(0.20, 0.018, 0.024), vec3(0.46, 0.048, 0.055), striation * 0.6 + coarseTex * 0.4);
        vec3 epicardialFat = vec3(0.78, 0.56, 0.20);

        float upperVesselMask = smoothstep(0.04, 0.32, fragPosition.y);
        float venousRegion = smoothstep(-0.08, 0.12, -fragPosition.x + sin(fragPosition.y * 9.0) * 0.04) * upperVesselMask;
        float arterialRegion = (1.0 - venousRegion) * upperVesselMask;

        float fatGroove = smoothstep(0.54, 0.76, coarseTex) * (1.0 - upperVesselMask * 0.6);
        vec3 heartAlbedo = mix(darkMuscle, epicardialFat, fatGroove * 0.75);
        heartAlbedo = mix(heartAlbedo, vec3(0.68, 0.07, 0.06), arterialRegion * 0.85);
        heartAlbedo = mix(heartAlbedo, vec3(0.10, 0.16, 0.44), venousRegion * 0.88);

        // Koroner damarlar sadece kas oluklarında ince kırmızı hatlar olarak görünür
        heartAlbedo = mix(heartAlbedo, vec3(0.85, 0.05, 0.05), vessels * 0.78);

        vec3 litColor = heartAlbedo * ao * (vec3(0.06, 0.04, 0.04) + vec3(1.08, 0.98, 0.92) * diffKey + vec3(0.55, 0.68, 0.85) * diffFill)
                      + vec3(0.80, 0.09, 0.06) * sss * 0.55
                      + vec3(1.0, 0.98, 0.95) * (wetSharp + wetBroad)
                      + vec3(0.85, 0.22, 0.18) * fresnel * 0.22;

        litColor = ACESFilm(litColor * 1.22);
        litColor = pow(litColor, vec3(1.0 / 2.2));
        finalColor = vec4(litColor, 1.0);

    } else {
        float scanline = 0.88 + 0.12 * sin(fragPosition.y * 120.0 - time * 5.0);
        vec3 baseGlow = holoColor * (0.28 + diffKey * 0.55 + fresnel * 1.35 + interactBoost * 0.45)
                      + vec3(0.95, 0.98, 1.0) * (wetSharp * 0.65 + wetBroad * 0.25);
        float alpha = clamp((0.22 + fresnel * 0.75) * scanline, 0.18, 0.96);
        finalColor = vec4(baseGlow, alpha);
    }
}
