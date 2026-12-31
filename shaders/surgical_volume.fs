#version 330 core

in vec3 vLocalPos;
out vec4 FragColor;

uniform sampler3D uVolumeTex;
uniform vec3 uCamLocalPos;

uniform vec3 uSlicePos;
uniform vec3 uSliceNormal;
uniform bool uEnableSlice;

uniform float uDensityThreshold;
uniform float uBoneThreshold;

vec2 intersectBox(vec3 orig, vec3 dir) {
    vec3 boxMin = vec3(-0.5);
    vec3 boxMax = vec3( 0.5);
    vec3 tMin = (boxMin - orig) / dir;
    vec3 tMax = (boxMax - orig) / dir;
    vec3 t1 = min(tMin, tMax);
    vec3 t2 = max(tMin, tMax);
    float tNear = max(max(t1.x, t1.y), t1.z);
    float tFar = min(min(t2.x, t2.y), t2.z);
    return vec2(max(tNear, 0.0), tFar);
}

vec4 applySurgicalTransferFunction(float density) {
    if (density < uDensityThreshold) {
        return vec4(0.0);
    }
    if (density < uBoneThreshold) {
        float alpha = (density - uDensityThreshold) * 0.25;
        return vec4(0.1, 0.75, 0.95, alpha);
    }
    float boneAlpha = clamp((density - uBoneThreshold) * 1.8, 0.2, 0.95);
    return vec4(0.95, 0.96, 1.0, boneAlpha);
}

void main() {
    vec3 rayDir = normalize(vLocalPos - uCamLocalPos);
    vec2 hit = intersectBox(uCamLocalPos, rayDir);
    
    if (hit.x >= hit.y) discard;

    float stepSize = 0.004;
    vec3 currentPos = uCamLocalPos + rayDir * hit.x;
    vec3 stepVec = rayDir * stepSize;
    
    vec4 accumColor = vec4(0.0);
    float dist = hit.x;

    while (dist < hit.y && accumColor.a < 0.98) {
        bool isClipped = false;
        if (uEnableSlice) {
            float planeDist = dot(currentPos - uSlicePos, normalize(uSliceNormal));
            if (planeDist > 0.0) {
                isClipped = true;
            }
        }

        if (!isClipped) {
            vec3 texCoord = currentPos + 0.5;
            float density = texture(uVolumeTex, texCoord).r;

            vec4 src = applySurgicalTransferFunction(density);
            
            src.rgb *= src.a;
            accumColor += src * (1.0 - accumColor.a);
        }

        currentPos += stepVec;
        dist += stepSize;
    }

    if (accumColor.a < 0.01) discard;
    FragColor = accumColor;
}
