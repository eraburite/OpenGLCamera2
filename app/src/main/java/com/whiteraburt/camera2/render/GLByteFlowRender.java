package com.byteflow.openglcamera2.render;

import android.content.res.Resources;
import android.graphics.Bitmap;
import android.graphics.Matrix;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.util.Log;
import android.util.Size;

import com.byteflow.core.render.ByteFlowRenderer;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * App-layer adapter: binds the core {@link ByteFlowRenderer} to a
 * {@link GLSurfaceView} and adds UI concerns (shader loading from assets,
 * pixel capture / JPEG export). All rendering logic lives in :core.
 */
public class GLByteFlowRender implements GLSurfaceView.Renderer {
    private static final String TAG = "GLByteFlowRender";

    private final ByteFlowRenderer mRenderer = new ByteFlowRenderer();
    private GLSurfaceView mGLSurfaceView;
    public volatile boolean mReadPixels = false;
    private Size mCurrentImgSize;
    private String mImagePath;
    private Callback mCallback;

    public void init(GLSurfaceView surfaceView) {
        mGLSurfaceView = surfaceView;
        mGLSurfaceView.setEGLContextClientVersion(2);
        mGLSurfaceView.setRenderer(this);
        mGLSurfaceView.setRenderMode(GLSurfaceView.RENDERMODE_WHEN_DIRTY);
        mRenderer.Init();
    }

    public void requestRender() {
        if (mGLSurfaceView != null) {
            mGLSurfaceView.requestRender();
        }
    }

    public void setTransformMatrix(int degree, int mirror) {
        mRenderer.SetTransform(0, 0, 1, 1, degree, mirror);
    }

    public void setRenderFrame(int format, byte[] data, int width, int height) {
        mRenderer.UpdateFrame(format, data, width, height);
    }

    public void setParamsInt(int paramType, int param) {
        mRenderer.SetParamInt(paramType, param);
    }

    public int getParamsInt(int paramType) {
        return mRenderer.GetParamInt(paramType);
    }

    public void loadLutImage(int index, int format, int width, int height, byte[] bytes) {
        mRenderer.LoadLut(index, format, width, height, bytes);
    }

    /** Loads a GLSL fragment shader from the core module's assets. */
    public void loadShaderFromAssetsFile(int shaderIndex, Resources r) {
        String script = readShaderAsset(r, "shaders/fshader_" + shaderIndex + ".glsl");
        if (script != null) {
            mRenderer.LoadShader(shaderIndex, script);
        }
    }

    private static String readShaderAsset(Resources r, String path) {
        try (InputStream in = r.getAssets().open(path);
             ByteArrayOutputStream baos = new ByteArrayOutputStream()) {
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) != -1) {
                baos.write(buf, 0, n);
            }
            return new String(baos.toByteArray(), "UTF-8").replaceAll("\\r\\n", "\n");
        } catch (Exception e) {
            Log.e(TAG, "readShaderAsset: " + path, e);
            return null;
        }
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        mRenderer.OnSurfaceCreated();
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        mRenderer.OnSurfaceChanged(width, height);
    }

    @Override
    public void onDrawFrame(GL10 gl) {
        mRenderer.OnDrawFrame();
        if (mReadPixels) {
            saveToLocal(createBitmapFromGLSurface(0, 0, mCurrentImgSize.getWidth(),
                    mCurrentImgSize.getHeight()), mImagePath);
            mReadPixels = false;
        }
    }

    public void unInit() {
        mRenderer.UnInit();
        mRenderer.delete();
    }

    public void addCallback(Callback callback) {
        mCallback = callback;
    }

    private Bitmap createBitmapFromGLSurface(int x, int y, int w, int h) {
        ByteBuffer buffer = ByteBuffer.allocate(w * h * 4);
        GLES20.glReadPixels(x, y, w, h, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, buffer);
        Bitmap bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        bitmap.copyPixelsFromBuffer(buffer);
        Matrix matrix = new Matrix();
        matrix.setRotate(180);
        matrix.postScale(-1, 1);
        return Bitmap.createBitmap(bitmap, 0, 0, w, h, matrix, false);
    }

    public void readPixels(Size size, String imagePath) {
        mCurrentImgSize = new Size(size.getWidth(), size.getHeight());
        mImagePath = imagePath;
        mReadPixels = true;
    }

    private void saveToLocal(Bitmap bitmap, String imgPath) {
        File file = new File(imgPath);
        if (file.exists()) {
            file.delete();
        }
        try (FileOutputStream out = new FileOutputStream(file)) {
            if (bitmap.compress(Bitmap.CompressFormat.JPEG, 90, out)) {
                out.flush();
                if (mCallback != null) mCallback.onReadPixelsSaveToLocal(file.getAbsolutePath());
            }
            bitmap.recycle();
        } catch (IOException e) {
            Log.e(TAG, "saveToLocal: " + imgPath, e);
        }
    }

    public interface Callback {
        void onReadPixelsSaveToLocal(String imgPath);
    }
}
