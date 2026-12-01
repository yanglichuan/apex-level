#include "gl_renderer.hpp"
#include "native_sensor_loop.hpp"

#include <jni.h>
#include <memory>

namespace {

struct EngineHandle {
    apex::NativeSensorLoop sensorLoop;
    apex::GlRenderer renderer;
};

EngineHandle* fromHandle(jlong handle) noexcept {
    return reinterpret_cast<EngineHandle*>(handle);
}

} // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeCreateEngine(
    JNIEnv* /*env*/,
    jobject /*thiz*/
) {
    auto* engine = new EngineHandle();
    engine->renderer.attachSensorLoop(&engine->sensorLoop);
    return reinterpret_cast<jlong>(engine);
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeDestroyEngine(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    EngineHandle* engine = fromHandle(handle);
    if (engine != nullptr) {
        engine->sensorLoop.stop();
        delete engine;
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeStartSensors(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->sensorLoop.start();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeStopSensors(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->sensorLoop.stop();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeOnSurfaceCreated(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.onSurfaceCreated();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeOnSurfaceChanged(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle,
    jint width,
    jint height
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.onSurfaceChanged(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeOnDrawFrame(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.onDrawFrame();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeSetMode(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle,
    jint modeOrdinal
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        const int clamped = (modeOrdinal >= 0 && modeOrdinal <= 2) ? modeOrdinal : 0;
        engine->renderer.setMode(static_cast<apex::InstrumentMode>(clamped));
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeSetHold(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle,
    jboolean isHold
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.setHoldActive(isHold == JNI_TRUE);
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeCalibrate(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.triggerCalibrate();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeClearCalibration(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.clearCalibration();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeResetPeak(
    JNIEnv* /*env*/,
    jobject /*thiz*/,
    jlong handle
) {
    if (EngineHandle* engine = fromHandle(handle)) {
        engine->renderer.resetPeak();
    }
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeSetCalibrationMatrix(
    JNIEnv* env,
    jobject /*thiz*/,
    jlong handle,
    jfloatArray matrix9,
    jboolean isActive
) {
    EngineHandle* engine = fromHandle(handle);
    if (engine == nullptr || matrix9 == nullptr || env->GetArrayLength(matrix9) != 9) {
        return;
    }
    jfloat buf[9]{};
    env->GetFloatArrayRegion(matrix9, 0, 9, buf);
    engine->renderer.setCalibrationMatrix(buf, isActive == JNI_TRUE);
}

JNIEXPORT jfloatArray JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeGetCalibrationMatrix(
    JNIEnv* env,
    jobject /*thiz*/,
    jlong handle
) {
    jfloatArray result = env->NewFloatArray(9);
    if (result == nullptr) {
        return nullptr;
    }
    if (EngineHandle* engine = fromHandle(handle)) {
        jfloat buf[9]{};
        engine->renderer.getCalibrationMatrix(buf);
        env->SetFloatArrayRegion(result, 0, 9, buf);
    }
    return result;
}

JNIEXPORT void JNICALL
Java_com_ko_apexlevel_nativeengine_NativeBridge_nativeReadTelemetry(
    JNIEnv* env,
    jobject /*thiz*/,
    jlong handle,
    jfloatArray outFloats,
    jintArray outFlags
) {
    EngineHandle* engine = fromHandle(handle);
    if (engine == nullptr || outFloats == nullptr || outFlags == nullptr) {
        return;
    }
    if (env->GetArrayLength(outFloats) < 9 || env->GetArrayLength(outFlags) < 7) {
        return;
    }

    const apex::HudTelemetry t = engine->renderer.getTelemetry();
    const jfloat fVals[9] = {
        t.rollDeg,
        t.pitchDeg,
        t.totalTiltDeg,
        t.edgeAngleDeg,
        t.edgeDeviationDeg,
        t.rmsJitterDeg,
        t.peakTiltDeg,
        t.renderFps,
        t.sensorHz
    };
    const jint bVals[7] = {
        t.isUprightEdge ? 1 : 0,
        t.isLevelLocked ? 1 : 0,
        t.isFortyFiveLocked ? 1 : 0,
        t.hasCalibration ? 1 : 0,
        t.isHoldActive ? 1 : 0,
        t.isGyroActive ? 1 : 0,
        t.hasAccelerometer ? 1 : 0
    };
    env->SetFloatArrayRegion(outFloats, 0, 9, fVals);
    env->SetIntArrayRegion(outFlags, 0, 7, bVals);
}

} // extern "C"
