package com.ko.apexlevel.ui

import android.content.Context
import android.opengl.GLSurfaceView
import android.util.AttributeSet
import android.view.SurfaceHolder
import com.ko.apexlevel.display.RefreshRateController
import com.ko.apexlevel.nativeengine.NativeBridge
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

/**
 * Hardware-accelerated OpenGL ES 3.0 instrument surface locked to peak display refresh rate.
 */
class LevelGlSurfaceView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : GLSurfaceView(context, attrs) {

    private var bridge: NativeBridge? = null
    private var targetRefreshHz: Float = 60.0f

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 0, 0)
        preserveEGLContextOnPause = true
    }

    fun attachBridge(nativeBridge: NativeBridge, targetHz: Float) {
        bridge = nativeBridge
        targetRefreshHz = targetHz
        setRenderer(NativeGlRenderer(nativeBridge))
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun updateTargetRefreshRate(targetHz: Float) {
        targetRefreshHz = targetHz
        val surface = holder.surface
        if (surface != null && surface.isValid) {
            RefreshRateController.applySurfaceFrameRate(surface, targetHz)
        }
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        super.surfaceCreated(holder)
        RefreshRateController.applySurfaceFrameRate(holder.surface, targetRefreshHz)
    }

    private class NativeGlRenderer(private val bridge: NativeBridge) : Renderer {
        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            bridge.onSurfaceCreated()
        }

        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
            bridge.onSurfaceChanged(width, height)
        }

        override fun onDrawFrame(gl: GL10?) {
            bridge.onDrawFrame()
        }
    }
}
