#import <Vision/Vision.h>
#import <CoreVideo/CoreVideo.h>
#include <opencv2/opencv.hpp>

struct VisionOutput {
    bool faceOk;
    float eyeX, eyeY, eyeZ;
    int handCount;
    float hand1[21][3];
    float hand2[21][3];
};

extern "C" void ProcessFrameAppleVision(const cv::Mat& bgrFrame, VisionOutput* out) {
    @autoreleasepool {
        out->faceOk = false;
        out->handCount = 0;

        cv::Mat rgba;
        cv::cvtColor(bgrFrame, rgba, cv::COLOR_BGR2RGBA);

        CVPixelBufferRef pxBuf = nullptr;
        CVPixelBufferCreateWithBytes(
            kCFAllocatorDefault, rgba.cols, rgba.rows,
            kCVPixelFormatType_32BGRA, rgba.data, rgba.step,
            nullptr, nullptr, nullptr, &pxBuf
        );
        if (!pxBuf) return;

        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCVPixelBuffer:pxBuf options:@{}];
        VNDetectFaceLandmarksRequest *faceReq = [[VNDetectFaceLandmarksRequest alloc] init];
        VNDetectHumanHandPoseRequest *handReq = [[VNDetectHumanHandPoseRequest alloc] init];
        handReq.maximumHandCount = 2;

        [handler performRequests:@[faceReq, handReq] error:nil];

        // 1. Goz ve Kafa Merkezi (Apple Neural Engine)
        if (faceReq.results.count > 0) {
            VNFaceObservation *face = faceReq.results.firstObject;
            CGRect bb = face.boundingBox;
            float cx = bb.origin.x + bb.size.width * 0.5f;
            float cy = 1.0f - (bb.origin.y + bb.size.height * 0.62f);
            out->faceOk = true;
            out->eyeX = (cx - 0.5f) * 3.8f;
            out->eyeY = -(cy - 0.5f) * 2.5f;
            out->eyeZ = std::clamp(0.65f / std::max(0.08f, (float)bb.size.width), 1.4f, 3.8f);
        }

        // 2. 21 Parmak Eklemi (Cift El Destekli Apple Neural Engine)
        NSArray<VNHumanHandPoseObservation *> *hands = handReq.results;
        out->handCount = (int)std::min((NSUInteger)2, hands.count);

        VNHumanHandPoseObservationJointName jointNames[21] = {
            VNHumanHandPoseObservationJointNameWrist,
            VNHumanHandPoseObservationJointNameThumbCMC, VNHumanHandPoseObservationJointNameThumbMP, VNHumanHandPoseObservationJointNameThumbIP, VNHumanHandPoseObservationJointNameThumbTip,
            VNHumanHandPoseObservationJointNameIndexMCP, VNHumanHandPoseObservationJointNameIndexPIP, VNHumanHandPoseObservationJointNameIndexDIP, VNHumanHandPoseObservationJointNameIndexTip,
            VNHumanHandPoseObservationJointNameMiddleMCP, VNHumanHandPoseObservationJointNameMiddlePIP, VNHumanHandPoseObservationJointNameMiddleDIP, VNHumanHandPoseObservationJointNameMiddleTip,
            VNHumanHandPoseObservationJointNameRingMCP, VNHumanHandPoseObservationJointNameRingPIP, VNHumanHandPoseObservationJointNameRingDIP, VNHumanHandPoseObservationJointNameRingTip,
            VNHumanHandPoseObservationJointNameLittleMCP, VNHumanHandPoseObservationJointNameLittlePIP, VNHumanHandPoseObservationJointNameLittleDIP, VNHumanHandPoseObservationJointNameLittleTip
        };

        for (int h = 0; h < out->handCount; h++) {
            NSDictionary<VNHumanHandPoseObservationJointName, VNRecognizedPoint *> *pts = [hands[h] recognizedPointsForJointsGroupName:VNHumanHandPoseObservationJointsGroupNameAll error:nil];
            for (int j = 0; j < 21; j++) {
                VNRecognizedPoint *p = pts[jointNames[j]];
                float x = p ? p.location.x : 0.5f;
                float y = p ? (1.0f - p.location.y) : 0.5f;
                if (h == 0) {
                    out->hand1[j][0] = (x - 0.5f) * 2.5f;
                    out->hand1[j][1] = -(y - 0.5f) * 1.7f;
                    out->hand1[j][2] = -0.25f;
                } else {
                    out->hand2[j][0] = (x - 0.5f) * 2.5f;
                    out->hand2[j][1] = -(y - 0.5f) * 1.7f;
                    out->hand2[j][2] = -0.25f;
                }
            }
        }
        CVPixelBufferRelease(pxBuf);
    }
}
