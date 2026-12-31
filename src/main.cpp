#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <opencv2/opencv.hpp>
#include <thread>
#include <mutex>
#include <atomic>
#include <cmath>
#include "voice_cmd.h"
#include <vector>
#include <algorithm>

struct VisionOutput {
    bool faceOk;
    float eyeX, eyeY, eyeZ;
    int handCount;
    float hand1[21][3];
    float hand2[21][3];
};

extern "C" void ProcessFrameAppleVision(const cv::Mat& bgrFrame, VisionOutput* out);

struct OneEuroFilter {
    float minCutoff, beta, dCutoff;
    float xPrev = 0.0f, dxPrev = 0.0f;
    bool initialized = false;

    OneEuroFilter(float mc = 2.0f, float b = 0.25f, float dc = 1.0f)
        : minCutoff(mc), beta(b), dCutoff(dc) {}

    float alpha(float cutoff, float dt) {
        float tau = 1.0f / (2.0f * PI * cutoff);
        return 1.0f / (1.0f + tau / dt);
    }

    float filter(float x, float dt) {
        if (!initialized) {
            xPrev = x;
            initialized = true;
            return x;
        }
        if (dt <= 0.0001f) dt = 0.016f;
        float dx = (x - xPrev) / dt;
        float edx = dxPrev + alpha(dCutoff, dt) * (dx - dxPrev);
        dxPrev = edx;
        float cutoff = minCutoff + beta * std::fabs(edx);
        float a = alpha(cutoff, dt);
        float xHat = xPrev + a * (x - xPrev);
        xPrev = xHat;
        return xHat;
    }
};

Matrix ComputeOffAxisProjection(Vector3 eyePos, float screenW, float screenH, float nearPlane, float farPlane) {
    float dist = std::max(0.4f, eyePos.z);
    float scale = nearPlane / dist;
    float left   = (-screenW * 0.5f - eyePos.x) * scale;
    float right  = ( screenW * 0.5f - eyePos.x) * scale;
    float bottom = (-screenH * 0.5f - eyePos.y) * scale;
    float top    = ( screenH * 0.5f - eyePos.y) * scale;
    return MatrixFrustum(left, right, bottom, top, nearPlane, farPlane);
}


struct SmartModel {
    Model model;
    bool loaded = false;
    Vector3 centerOffset = {0, 0, 0};
    float normScale = 1.0f;
};

SmartModel LoadNormalizedModel(const char* path, Shader shader) {
    SmartModel sm;
    const char* resolved = FileExists(path) ? path : (FileExists(TextFormat("../%s", path)) ? TextFormat("../%s", path) : nullptr);
    if (resolved) {
        sm.model = LoadModel(resolved);
        if (sm.model.meshCount > 0) {
            BoundingBox bb = GetModelBoundingBox(sm.model);
            Vector3 size = Vector3Subtract(bb.max, bb.min);
            float maxDim = fmaxf(size.x, fmaxf(size.y, size.z));
            if (maxDim > 0.0001f) sm.normScale = 1.45f / maxDim;
            sm.centerOffset = Vector3Scale(Vector3Add(bb.min, bb.max), -0.5f * sm.normScale);
            for (int i = 0; i < sm.model.materialCount; i++) {
                sm.model.materials[i].shader = shader;
            }
            sm.loaded = true;
        }
    }
    return sm;
}

void DrawSmartModel(SmartModel& sm, Matrix rot, Vector3 pos, float extraScale) {
    float s = sm.normScale * extraScale;
    Vector3 off = Vector3Transform(Vector3Scale(sm.centerOffset, extraScale), rot);
    sm.model.transform = rot;
    DrawModel(sm.model, Vector3Add(pos, off), s, WHITE);
}

int main() {
    const int screenWidth = 1280;
    const int screenHeight = 800;

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
    SetConfigFlags(FLAG_MSAA_4X_HINT); InitVoiceCommands();
    InitWindow(screenWidth, screenHeight, "AetherHolo-3D | 60FPS Neural Engine Spatial Hologram");
    SetTargetFPS(60);

    Shader holoShader = LoadShader(FileExists("shaders/hologram.vs") ? "shaders/hologram.vs" : "../shaders/hologram.vs", FileExists("shaders/hologram.fs") ? "shaders/hologram.fs" : "../shaders/hologram.fs");
    int viewPosLoc = GetShaderLocation(holoShader, "viewPos");
    int timeLoc = GetShaderLocation(holoShader, "time");
    int colorLoc = GetShaderLocation(holoShader, "holoColor");
    int boostLoc = GetShaderLocation(holoShader, "interactBoost");
    int clipLoc = GetShaderLocation(holoShader, "clipY");
    int layerLoc = GetShaderLocation(holoShader, "layerType");
    int texFlagLoc = GetShaderLocation(holoShader, "hasTexture");

    Model ringOuter = LoadModelFromMesh(GenMeshTorus(0.14f, 1.15f, 24, 64));
    Model ringMid   = LoadModelFromMesh(GenMeshTorus(0.18f, 0.78f, 24, 48));
    Model coreSphere = LoadModelFromMesh(GenMeshSphere(0.42f, 32, 32));
    Model bladeCylinder = LoadModelFromMesh(GenMeshCylinder(0.06f, 0.95f, 12));

    ringOuter.materials[0].shader = holoShader;
    ringMid.materials[0].shader = holoShader;
    coreSphere.materials[0].shader = holoShader;
    bladeCylinder.materials[0].shader = holoShader;

    // 150 Adet Uzamsal Derinlik Parcacigi (Paralaks Etkisini Guclendirir)
    std::vector<Vector3> dustParticles(150);
    for (int i = 0; i != 150; i++) {
        dustParticles[i] = {
            (GetRandomValue(-120, 120) / 100.0f),
            (GetRandomValue(-75, 75) / 100.0f),
            -(GetRandomValue(10, 290) / 100.0f)
        };
    }

    // Asenkron Kamera ve Apple Neural Engine Is Parcacigi (60 FPS Icin)
    std::mutex visionMtx;
    VisionOutput sharedVision{};
    cv::Mat sharedPip(165, 220, CV_8UC4, cv::Scalar(0, 0, 0, 255));
    std::atomic<bool> running{true};
    std::atomic<bool> newPipReady{false};
std::atomic<float> visionLatencyMs{0.0f};
float modelScale = 1.0f;
float sliceY = 1.50f;
int organIndex = 0;

    std::thread visionThread([&]() {
        cv::VideoCapture cap(0);
        cap.set(cv::CAP_PROP_FRAME_WIDTH, 640);
        cap.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
        cv::Mat frame, pipSmall, pipRGBA;

        while (running.load()) {
            if (!cap.isOpened() || !cap.read(frame)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }
            cv::flip(frame, frame, 1);
            VisionOutput localOut{};
            auto t0 = std::chrono::high_resolution_clock::now();
        ProcessFrameAppleVision(frame, &localOut);
        auto t1 = std::chrono::high_resolution_clock::now();
        visionLatencyMs.store(std::chrono::duration<float, std::milli>(t1 - t0).count());

            if (localOut.faceOk) {
                int ex = (int)((localOut.eyeX / 3.8f + 0.5f) * frame.cols);
                int ey = (int)((-localOut.eyeY / 2.5f + 0.5f) * frame.rows);
                cv::circle(frame, cv::Point(ex, ey), 9, cv::Scalar(0, 255, 180), 2);
            }
            for (int h = 0; h != localOut.handCount; h++) {
                const float (*pts)[3] = (h == 0) ? localOut.hand1 : localOut.hand2;
                for (int j = 0; j != 21; j++) {
                    int px = (int)((pts[j][0] / 2.5f + 0.5f) * frame.cols);
                    int py = (int)((-pts[j][1] / 1.7f + 0.5f) * frame.rows);
                    cv::circle(frame, cv::Point(px, py), 4, cv::Scalar(0, 215, 255), -1);
                }
            }

            cv::resize(frame, pipSmall, cv::Size(220, 165));
            cv::cvtColor(pipSmall, pipRGBA, cv::COLOR_BGR2RGBA);

            {
                std::lock_guard<std::mutex> lock(visionMtx);
                sharedVision = localOut;
                pipRGBA.copyTo(sharedPip);
                newPipReady.store(true);
            }
        }
    });

    OneEuroFilter headXFilter(2.8f, 0.35f);
    OneEuroFilter headYFilter(2.8f, 0.35f);
    OneEuroFilter headZFilter(2.0f, 0.15f);
    OneEuroFilter handXFilter(3.5f, 0.28f);
    OneEuroFilter handYFilter(3.5f, 0.28f);
    OneEuroFilter spreadFilter(3.0f, 0.22f);

    Vector3 eyePos = {0.0f, 0.0f, 2.5f};
    Vector2 handNorm = {0.0f, 0.0f};
    Vector3 h1Joints[21]{}, h2Joints[21]{};
    int activeHands = 0;
    bool faceLocked = false;
    bool isPinching = false;
    float rotY = 0.0f, rotX = 0.0f;
    float targetRotY = 0.0f, targetRotX = 0.0f;
    float explodeFactor = 0.0f;
    bool showHUD = true;
    std::string lastVoiceCmd = "LISTENING (Show heart / Show brain / Reset view)";
    double lastVoiceLatencyMs = 0.0;
    int voiceCmdCount = 0;
    int activeMode = 1;

    const int fingerEdges[20][2] = {
        {0,1},{1,2},{2,3},{3,4},
        {0,5},{5,6},{6,7},{7,8},
        {5,9},{9,10},{10,11},{11,12},
        {9,13},{13,14},{14,15},{15,16},
        {13,17},{0,17},{17,18},{18,19}
    };

    Image pipImg = GenImageColor(220, 165, BLACK);
    Texture2D pipTex = LoadTextureFromImage(pipImg);
    UnloadImage(pipImg);

    SmartModel glbHeartOuter = LoadNormalizedModel("assets/heart_outer.obj", holoShader);
    SmartModel glbHeartPBR = LoadNormalizedModel("assets/heart.glb", holoShader);
    SmartModel glbHeartInner = LoadNormalizedModel("assets/heart_inner.obj", holoShader);
    SmartModel glbHeartVessels = LoadNormalizedModel("assets/heart_vessels.obj", holoShader);
    // Align both layers with identical scale & offset
    if (glbHeartOuter.loaded && glbHeartInner.loaded) {
        glbHeartOuter.normScale = 0.92f; glbHeartOuter.centerOffset = {0,0,0};
        
        if (glbHeartVessels.loaded) { glbHeartVessels.normScale = 0.84f; glbHeartVessels.centerOffset = {0,0,0}; } 
    }
    SmartModel glbBrainPBR = LoadNormalizedModel("assets/brain.glb", holoShader);
    SmartModel glbBrainCortex = LoadNormalizedModel("assets/brain_cortex.obj", holoShader);
    SmartModel glbBrainTracts = LoadNormalizedModel("assets/brain_tracts.obj", holoShader);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float time = (float)GetTime();

        if (IsKeyPressed(KEY_ONE)) activeMode = 1;
        if (IsKeyPressed(KEY_TWO)) { activeMode = 2; sliceY = 1.50f; }
        if (activeMode == 2 && (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_O))) { organIndex = (organIndex + 1) % 2; sliceY = 1.50f; }
        
        
        if (IsKeyPressed(KEY_THREE)) activeMode = 3;

        VisionOutput vOut{};
        {
            std::lock_guard<std::mutex> lock(visionMtx);
            vOut = sharedVision;
            if (newPipReady.load()) {
                UpdateTexture(pipTex, sharedPip.data);
                newPipReady.store(false);
            }
        }

        if (vOut.faceOk) {
            faceLocked = true;
            eyePos.x = headXFilter.filter(vOut.eyeX, dt);
            eyePos.y = headYFilter.filter(vOut.eyeY, dt);
            eyePos.z = headZFilter.filter(vOut.eyeZ, dt);
        } else {
            faceLocked = false;
        }

        activeHands = vOut.handCount;
        isPinching = false;

        if (activeHands != 0) {
            for (int j = 0; j != 21; j++) {
                h1Joints[j].x = Lerp(h1Joints[j].x, vOut.hand1[j][0], 26.0f * dt);
                h1Joints[j].y = Lerp(h1Joints[j].y, vOut.hand1[j][1], 26.0f * dt);
                h1Joints[j].z = vOut.hand1[j][2];

                if (activeHands == 2) {
                    h2Joints[j].x = Lerp(h2Joints[j].x, vOut.hand2[j][0], 26.0f * dt);
                    h2Joints[j].y = Lerp(h2Joints[j].y, vOut.hand2[j][1], 26.0f * dt);
                    h2Joints[j].z = vOut.hand2[j][2];
                }
            }

            if (activeHands == 2) {
                float midX = (h1Joints[9].x + h2Joints[9].x) * 0.5f;
                float midY = -(h1Joints[9].y + h2Joints[9].y) * 0.5f;
                handNorm.x = handXFilter.filter(midX, dt);
                handNorm.y = handYFilter.filter(midY, dt);
                targetRotY = handNorm.x * 165.0f;
                targetRotX = handNorm.y * 100.0f;

                float twoHandDist = Vector3Distance(h1Joints[9], h2Joints[9]);
                float rawSpread = std::clamp((twoHandDist - 0.35f) * 1.15f, 0.0f, 1.0f);
                explodeFactor = spreadFilter.filter(rawSpread, dt);
            } else {
                handNorm.x = handXFilter.filter(h1Joints[9].x, dt);
                handNorm.y = handYFilter.filter(-h1Joints[9].y, dt);

                float pinchDist = Vector3Distance(h1Joints[4], h1Joints[8]);
                if (pinchDist < 0.09f) {
                    // Basparmak ve isaret parmagi birlestiginde modeli tutar ve dondurur
                    isPinching = true;
                    targetRotY = handNorm.x * 180.0f;
                    targetRotX = handNorm.y * 110.0f;
                }
                float rawSpread = std::clamp((pinchDist - 0.09f) * 3.0f, 0.0f, 1.0f);
                explodeFactor = spreadFilter.filter(rawSpread, dt);
                if (false) {
                    float rawSpread = isPinching ? 0.0f : std::clamp((pinchDist - 0.14f) * 2.5f, 0.0f, 1.0f);
                    explodeFactor = spreadFilter.filter(rawSpread, dt);
                }
            }
        } else if (explodeFactor < 0.08f) {
            // Sadece model kapaliysa kendi etrafinda yavasca doner; parcalara ayrildiysa HAVADA SABIT KALIR!
            targetRotY += 24.0f * dt;
            targetRotX = sinf(time * 0.8f) * 10.0f;
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            Vector2 md = GetMouseDelta();
            targetRotY += md.x * 0.45f;
            targetRotX += md.y * 0.45f;
        }
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            modelScale = std::clamp(modelScale + wheel * 0.18f, 0.45f, 6.5f);
        }
        if (IsKeyPressed(KEY_E)) { modelScale = (modelScale > 3.0f) ? 1.0f : 4.6f; }
        if (IsKeyPressed(KEY_SPACE)) {
            explodeFactor = 0.0f;
            targetRotX = 0.0f;
            modelScale = 1.0f;
            sliceY = 1.50f;
        }

        rotY = Lerp(rotY, targetRotY, 10.0f * dt);
        rotX = Lerp(rotX, targetRotX, 10.0f * dt);

        float camPos[3] = {eyePos.x, eyePos.y, eyePos.z};
        SetShaderValue(holoShader, viewPosLoc, camPos, SHADER_UNIFORM_VEC3);
        SetShaderValue(holoShader, timeLoc, &time, SHADER_UNIFORM_FLOAT);

        float cCyan[3]  = {0.05f, 0.88f, 1.0f};
        float cMed[3]   = {1.0f, 0.22f, 0.35f};
        float cTac[3]   = {0.15f, 1.0f, 0.45f};
        float cGold[3]  = {1.0f, 0.72f, 0.1f};

        float* activeCol = cCyan;
        if (activeHands != 0 && activeMode != 2) activeCol = cGold;
        else if (activeMode == 2) activeCol = cMed;
        else if (activeMode == 3) activeCol = cTac;


        float boost = (activeHands != 0) ? (0.4f + explodeFactor * 0.8f) : 0.0f;
        SetShaderValue(holoShader, colorLoc, activeCol, SHADER_UNIFORM_VEC3);
        float activeClip = 5.0f;
        SetShaderValue(holoShader, clipLoc, &activeClip, SHADER_UNIFORM_FLOAT);
        SetShaderValue(holoShader, boostLoc, &boost, SHADER_UNIFORM_FLOAT);

        
                double vLat = 0.0;
        std::string vCmd = PollVoiceCommand(vLat);
        if (!vCmd.empty()) {
            lastVoiceCmd = vCmd;
            lastVoiceLatencyMs = vLat;
            voiceCmdCount++;
            if (vCmd == "Show heart") { activeMode = 2; organIndex = 0; }
            else if (vCmd == "Show brain") { activeMode = 2; organIndex = 1; }
            else if (vCmd == "Reset view") { modelScale = 1.0f; explodeFactor = 0.0f; }
            else if (vCmd == "Toggle HUD") { showHUD = !showHUD; }
        }

        if (IsKeyPressed(KEY_H)) showHUD = !showHUD;
        BeginDrawing();
        ClearBackground((Color){2, 6, 12, 255});

        rlDrawRenderBatchActive();
        rlMatrixMode(RL_PROJECTION);
        rlLoadIdentity();
        Matrix proj = ComputeOffAxisProjection(eyePos, 2.6f, 1.625f, 0.1f, 50.0f);
        rlMultMatrixf(MatrixToFloat(proj));

        rlMatrixMode(RL_MODELVIEW);
        rlLoadIdentity();
        Matrix view = MatrixLookAt(eyePos, {eyePos.x, eyePos.y, 0.0f}, {0.0f, 1.0f, 0.0f});
        rlMultMatrixf(MatrixToFloat(view));

        Color gridColor = (Color){18, 110, 145, 110};
        for (float z = -3.0f; z <= 0.0f; z += 0.5f) {
            DrawLine3D({-1.3f, -0.81f, z}, { 1.3f, -0.81f, z}, gridColor);
            DrawLine3D({-1.3f,  0.81f, z}, { 1.3f,  0.81f, z}, gridColor);
            DrawLine3D({-1.3f, -0.81f, z}, {-1.3f,  0.81f, z}, gridColor);
            DrawLine3D({ 1.3f, -0.81f, z}, { 1.3f,  0.81f, z}, gridColor);
        }
        DrawLine3D({-1.3f, -0.81f, 0.0f}, {-1.3f, -0.81f, -3.0f}, SKYBLUE);
        DrawLine3D({ 1.3f, -0.81f, 0.0f}, { 1.3f, -0.81f, -3.0f}, SKYBLUE);
        DrawLine3D({-1.3f,  0.81f, 0.0f}, {-1.3f,  0.81f, -3.0f}, SKYBLUE);
        DrawLine3D({ 1.3f,  0.81f, 0.0f}, { 1.3f,  0.81f, -3.0f}, SKYBLUE);

        for (int i = 0; i != 150; i++) {
            float driftY = sinf(time * 0.6f + i) * 0.03f;
            DrawPoint3D({dustParticles[i].x, dustParticles[i].y + driftY, dustParticles[i].z}, (Color){0, 200, 255, 140});
        }

        if (activeMode != 2) BeginBlendMode(BLEND_ADDITIVE);
        Matrix baseRot = MatrixRotateXYZ({rotX * DEG2RAD, rotY * DEG2RAD, 0.0f});

        if (activeMode == 1) {
            Vector3 frontOffset = Vector3Transform({0.0f, 0.0f, explodeFactor * 0.90f}, baseRot);
            Vector3 backOffset  = Vector3Transform({0.0f, 0.0f, -explodeFactor * 0.90f}, baseRot);

            ringOuter.transform = MatrixMultiply(MatrixRotateZ(time * 0.8f), baseRot);
            DrawModel(ringOuter, {frontOffset.x, frontOffset.y, -1.0f + frontOffset.z}, 0.65f, WHITE);

            ringMid.transform = MatrixMultiply(MatrixRotateZ(-time * 1.6f), baseRot);
            DrawModel(ringMid, {0.0f, 0.0f, -1.0f}, 0.65f, WHITE);

            coreSphere.transform = baseRot;
            DrawModel(coreSphere, {backOffset.x, backOffset.y, -1.0f + backOffset.z}, 0.65f, WHITE);
            DrawLine3D({frontOffset.x, frontOffset.y, -1.0f + frontOffset.z}, {backOffset.x, backOffset.y, -1.0f + backOffset.z}, GOLD);

            for (int i = 0; i != 8; i++) {
                float angle = (i * 45.0f + time * 90.0f) * DEG2RAD;
                Vector3 radialOut = Vector3Transform({cosf(angle) * explodeFactor * 0.50f, sinf(angle) * explodeFactor * 0.50f, 0.0f}, baseRot);
                bladeCylinder.transform = MatrixMultiply(MatrixRotateZ(angle), baseRot);
                DrawModel(bladeCylinder, {radialOut.x, radialOut.y, -1.0f + radialOut.z}, 0.55f, WHITE);
            }
        } else if (activeMode == 2 && (glbHeartOuter.loaded || glbBrainCortex.loaded)) {
            float beat = 1.0f + ((organIndex == 0) ? 0.05f * powf(fmaxf(0.0f, sinf(time * 5.2f)), 6.0f) : 0.01f * sinf(time * 2.5f));
            if (organIndex == 0 && glbHeartOuter.loaded && glbHeartInner.loaded) {
                int lInner = 1, lOuter = 0;
                int hasTex = glbHeartPBR.loaded ? 1 : 0;
                SetShaderValue(holoShader, texFlagLoc, &hasTex, SHADER_UNIFORM_INT);
                SetShaderValue(holoShader, layerLoc, &lInner, SHADER_UNIFORM_INT);
                DrawSmartModel(glbHeartPBR.loaded ? glbHeartPBR : glbHeartInner, baseRot, {0.0f, 0.0f, -1.0f}, modelScale * beat);
                if (glbHeartVessels.loaded) { int lVes = 4; SetShaderValue(holoShader, layerLoc, &lVes, SHADER_UNIFORM_INT); DrawSmartModel(glbHeartVessels, baseRot, {0.0f, 0.0f, -1.0f}, modelScale * beat); }
            } else if (glbBrainCortex.loaded || glbBrainTracts.loaded) {
                if (glbBrainTracts.loaded) {
                    int lTracts = 5;
                    SetShaderValue(holoShader, layerLoc, &lTracts, SHADER_UNIFORM_INT);
                    DrawSmartModel(glbBrainTracts, baseRot, {0.0f, 0.02f, -1.0f}, modelScale * 0.80f * beat);
                }
                if (glbBrainCortex.loaded) {
                    int lCortex = 2;
                    Vector3 splitOff = Vector3Transform({explodeFactor * 0.55f, 0.0f, 0.0f}, baseRot);
                    SetShaderValue(holoShader, layerLoc, &lCortex, SHADER_UNIFORM_INT);
                    BeginBlendMode(BLEND_ALPHA);
                    DrawSmartModel(glbBrainCortex, baseRot, Vector3Add({0.0f, 0.0f, -1.0f}, splitOff), modelScale * 0.96f * beat);
                    EndBlendMode();
                }
            }
        } else if (activeMode == 2) {
            float beat = 1.0f + 0.12f * powf(sinf(time * 5.5f), 4.0f);
            coreSphere.transform = baseRot;
            DrawModel(coreSphere, {0.0f, 0.0f, -1.0f}, 0.85f * beat, WHITE);

            ringMid.transform = MatrixMultiply(MatrixRotateX(45.0f * DEG2RAD + time), baseRot);
            DrawModel(ringMid, {0.0f, 0.0f, -1.0f}, 0.72f + explodeFactor * 0.45f, WHITE);

            ringOuter.transform = MatrixMultiply(MatrixRotateY(-45.0f * DEG2RAD - time), baseRot);
            DrawModel(ringOuter, {0.0f, 0.0f, -1.0f}, 0.68f + explodeFactor * 0.65f, WHITE);
        } else {
            for (int x = -8; x != 9; x++) {
                for (int z = -8; z != 8; z++) {
                    float h1 = sinf(x * 0.5f + time) * cosf(z * 0.5f) * (0.25f + explodeFactor * 0.35f);
                    float h2 = sinf(x * 0.5f + time) * cosf((z + 1) * 0.5f) * (0.25f + explodeFactor * 0.35f);
                    Vector3 p1 = Vector3Transform({x * 0.12f, h1 - 0.2f, z * 0.12f}, baseRot);
                    Vector3 p2 = Vector3Transform({x * 0.12f, h2 - 0.2f, (z + 1) * 0.12f}, baseRot);
                    p1.z -= 1.0f; p2.z -= 1.0f;
                    DrawLine3D(p1, p2, (activeHands != 0) ? GOLD : GREEN);
                }
            }
            coreSphere.transform = baseRot;
            DrawModel(coreSphere, {0.0f, 0.35f + explodeFactor * 0.3f, -1.0f}, 0.25f, WHITE);
        }

        for (int h = 0; h != activeHands; h++) {
            Vector3* pts = (h == 0) ? h1Joints : h2Joints;
            for (int e = 0; e != 20; e++) {
                DrawLine3D(pts[fingerEdges[e][0]], pts[fingerEdges[e][1]], SKYBLUE);
            }
            DrawLine3D(pts[19], pts[20], SKYBLUE);
            for (int j = 0; j != 21; j++) {
                bool isTip = (j == 4 || j == 8 || j == 12 || j == 16 || j == 20);
                DrawSphere(pts[j], isTip ? 0.022f : 0.013f, isTip ? GOLD : WHITE);
            }
            DrawLine3D(pts[4], pts[8], isPinching ? GREEN : ORANGE);
        }
        if (activeHands == 2) {
            DrawLine3D(h1Joints[9], h2Joints[9], GOLD);
        }

        if (activeMode != 2) EndBlendMode();

        rlDrawRenderBatchActive();
        rlMatrixMode(RL_PROJECTION);
        rlLoadIdentity();
        rlOrtho(0, screenWidth, screenHeight, 0, -1, 1);
        rlMatrixMode(RL_MODELVIEW);
        rlLoadIdentity();

        DrawRectangle(16, 16, 650, 124, (Color){5, 15, 28, 200});
        if (showHUD) DrawRectangleLines(16, 16, 650, 124, (Color){0, 210, 255, 150});
        if (showHUD) DrawText("AETHERHOLO-3D // 60FPS NEURAL ENGINE 21-JOINT & EYE TRACKING", 28, 26, 17, (Color){0, 230, 255, 255});
        if (showHUD) DrawText(TextFormat("NEURAL EYE TRACKING: X=%.2f Y=%.2f Z=%.2f [%s]", eyePos.x, eyePos.y, eyePos.z, faceLocked ? "LOCKED" : "SEARCHING"), 28, 54, 14, faceLocked ? GREEN : ORANGE);
        if (showHUD) DrawText(activeHands != 0 ? TextFormat("HANDS: %d (%s) | EXPLODE SPREAD: %.0f%%", activeHands, activeHands == 2 ? "TWO-HAND SPREAD" : (isPinching ? "PINCH GRAB & ROTATE" : "FINGER SPREAD"), explodeFactor * 100.0f) : "HANDS: PINCH TO ROTATE | OPEN FINGERS OR 2 HANDS TO EXPLODE", 28, 76, 14, activeHands != 0 ? GOLD : SKYBLUE);
        if (showHUD) DrawText("MODES: [1] TURBINE  [2] MEDICAL (TAB: HEART/BRAIN)  [3] RADAR", 28, 104, 13, LIGHTGRAY);

        if (showHUD) DrawTexture(pipTex, screenWidth - 236, 16, WHITE);
        if (showHUD) DrawRectangleLines(screenWidth - 236, 16, 220, 165, faceLocked ? GREEN : RED);
        if (showHUD) DrawText(TextFormat("FPS: %d | NEURAL: %.1f ms", GetFPS(), visionLatencyMs.load()), screenWidth - 236, 188, 14, GREEN);

                EndDrawing();
    }

    running.store(false);
    if (visionThread.joinable()) visionThread.join();

    UnloadTexture(pipTex);
    UnloadShader(holoShader);
    UnloadModel(ringOuter);
    UnloadModel(ringMid);
    UnloadModel(coreSphere);
    UnloadModel(bladeCylinder);
    ShutdownVoiceCommands();
    CloseWindow();
    return 0;
}
