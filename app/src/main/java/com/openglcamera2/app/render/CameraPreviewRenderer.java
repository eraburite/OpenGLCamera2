package com.openglcamera2.app.render;

import android.content.res.Resources;
import android.graphics.Bitmap;
import android.graphics.Matrix;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.util.Log;
import android.util.Size;

import com.openglcamera2.core.render.CameraRenderer;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * 上层渲染适配器：把 :core 的 {@link CameraRenderer} 接到 {@link GLSurfaceView}。
 *
 * <p>这里只处理 UI 相关职责：从 assets 加载 GLSL、按需触发 glReadPixels 并导出
 * JPEG。所有 OpenGL 渲染逻辑都由 :core 完成。</p>
 */
public class CameraPreviewRenderer implements GLSurfaceView.Renderer {
    private static final String TAG = "CameraPreviewRenderer";

    private final CameraRenderer mRenderer = new CameraRenderer();
    private GLSurfaceView mSurfaceView;
    private volatile boolean mCaptureRequested;
    private Size mCaptureSize;
    private String mCapturePath;
    private CaptureCallback mCaptureCallback;

    /** 绑定到 GLSurfaceView 并初始化原生渲染上下文。 */
    public void init(GLSurfaceView surfaceView) {
        mSurfaceView = surfaceView;
        mSurfaceView.setEGLContextClientVersion(2);
        mSurfaceView.setRenderer(this);
        mSurfaceView.setRenderMode(GLSurfaceView.RENDERMODE_WHEN_DIRTY);
        mRenderer.init();
    }

    /** 有新预览帧或无外部纹理的滤镜切换时调用。 */
    public void requestRender() {
        if (mSurfaceView != null) {
            mSurfaceView.requestRender();
        }
    }

    public void setTransform(int degree, int mirror) {
        mRenderer.setTransform(0, 0, 1, 1, degree, mirror);
    }

    public void submitFrame(int format, byte[] data, int width, int height) {
        mRenderer.submitFrame(format, data, width, height);
    }

    public void setParam(int paramType, int value) {
        mRenderer.setParam(paramType, value);
    }

    public int getParam(int paramType) {
        return mRenderer.getParam(paramType);
    }

    public void loadLut(int index, int format, int width, int height, byte[] bytes) {
        mRenderer.loadLut(index, format, width, height, bytes);
    }

    /** 从 core 模块 assets 读取片元着色器并交给原生层重建 Program。 */
    public void loadShader(int shaderIndex, Resources resources) {
        String path = "shaders/fshader_" + shaderIndex + ".glsl";
        try (InputStream in = resources.getAssets().open(path);
             ByteArrayOutputStream baos = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[4096];
            int count;
            while ((count = in.read(buffer)) != -1) {
                baos.write(buffer, 0, count);
            }
            mRenderer.loadShader(shaderIndex,
                    new String(baos.toByteArray(), StandardCharsets.UTF_8).replace("\r\n", "\n"));
        } catch (Exception e) {
            Log.e(TAG, "loadShader failed: " + path, e);
        }
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        mRenderer.onSurfaceCreated();
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        mRenderer.onSurfaceChanged(width, height);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        mRenderer.drawFrame();
        if (mCaptureRequested && mCaptureSize != null) {
            Bitmap bitmap = createBitmapFromGLSurface(0, 0, mCaptureSize.getWidth(), mCaptureSize.getHeight());
            saveToLocal(bitmap, mCapturePath);
            mCaptureRequested = false;
        }
    }

    /** 释放原生上下文；调用后本实例不可继续使用。 */
    public void release() {
        mRenderer.release();
        mRenderer.delete();
    }

    public void setCaptureCallback(CaptureCallback callback) {
        mCaptureCallback = callback;
    }

    /** 请求在下一帧绘制完成后读取像素并保存。 */
    public void requestCapture(Size size, String imagePath) {
        mCaptureSize = new Size(size.getWidth(), size.getHeight());
        mCapturePath = imagePath;
        mCaptureRequested = true;
    }

    private static Bitmap createBitmapFromGLSurface(int x, int y, int width, int height) {
        ByteBuffer buffer = ByteBuffer.allocate(width * height * 4);
        GLES20.glReadPixels(x, y, width, height, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, buffer);
        Bitmap source = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        source.copyPixelsFromBuffer(buffer);
        Matrix matrix = new Matrix();
        matrix.setRotate(180);
        matrix.postScale(-1, 1);
        return Bitmap.createBitmap(source, 0, 0, width, height, matrix, false);
    }

    private void saveToLocal(Bitmap bitmap, String imagePath) {
        File file = new File(imagePath);
        if (file.exists() && !file.delete()) {
            Log.w(TAG, "Failed to remove existing capture: " + imagePath);
        }
        try (FileOutputStream out = new FileOutputStream(file)) {
            if (bitmap.compress(Bitmap.CompressFormat.JPEG, 90, out)) {
                out.flush();
                if (mCaptureCallback != null) {
                    mCaptureCallback.onCaptureSaved(file.getAbsolutePath());
                }
            }
        } catch (IOException e) {
            Log.e(TAG, "saveToLocal failed: " + imagePath, e);
        } finally {
            bitmap.recycle();
        }
    }

    /** 拍照导出结果回调。 */
    public interface CaptureCallback {
        void onCaptureSaved(String imagePath);
    }
}
