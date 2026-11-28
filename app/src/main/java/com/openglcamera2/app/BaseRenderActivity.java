package com.openglcamera2.app;

import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.hardware.camera2.CameraCharacteristics;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.util.DisplayMetrics;
import android.util.Size;
import android.view.MotionEvent;
import android.widget.RelativeLayout;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;
import androidx.core.app.ActivityCompat;

import com.openglcamera2.app.camera.CameraUtil;
import com.openglcamera2.app.gesture.MyGestureListener;
import com.openglcamera2.app.render.CameraPreviewRenderer;

import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;

import static com.openglcamera2.core.render.RenderConstants.DEFAULT_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.IMAGE_FORMAT_RGBA;

/** 渲染 Activity 公共基类：负责 GLSurfaceView 生命周期、尺寸适配和 LUT 资源加载。 */
public abstract class BaseRenderActivity extends AppCompatActivity implements MyGestureListener.SimpleGestureListener {
    protected CameraPreviewRenderer mPreviewRenderer;
    protected GLSurfaceView mGLSurfaceView;
    protected MyGestureListener mGestureDetector;
    protected int mCurrentShaderIndex = DEFAULT_SHADER_SLOT;
    protected Size mRootViewSize, mScreenSize;

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        mGLSurfaceView = new GLSurfaceView(this);
        mGestureDetector = new MyGestureListener(this, this);
        mPreviewRenderer = new CameraPreviewRenderer();
    }

    @Override
    protected void onResume() {
        super.onResume();
        Toast.makeText(this, "左滑或右滑切换滤镜", Toast.LENGTH_SHORT).show();
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        mGestureDetector.onTouchEvent(event);
        return super.onTouchEvent(event);
    }

    protected boolean hasPermissionsGranted(String[] permissions) {
        for (String permission : permissions) {
            if (ActivityCompat.checkSelfPermission(this, permission)
                    != PackageManager.PERMISSION_GRANTED) {
                return false;
            }
        }
        return true;
    }

    /** 根据前后置摄像头设置旋转角度与镜像标志。 */
    public void updateTransformMatrix(String cameraId) {
        int mirror = Integer.parseInt(cameraId) == CameraCharacteristics.LENS_FACING_FRONT ? 0 : 1;
        mPreviewRenderer.setTransform(90, mirror);
    }

    /** 让预览视图按屏幕可用空间等比缩放。 */
    public void updateGLSurfaceViewSize(Size previewSize) {
        Size fitSize = CameraUtil.getFitInScreenSize(previewSize.getWidth(), previewSize.getHeight(),
                getScreenSize().getWidth(), getScreenSize().getHeight());
        RelativeLayout.LayoutParams params = (RelativeLayout.LayoutParams) mGLSurfaceView.getLayoutParams();
        params.width = fitSize.getWidth();
        params.height = fitSize.getHeight();
        params.addRule(RelativeLayout.ALIGN_PARENT_TOP | RelativeLayout.CENTER_HORIZONTAL);
        mGLSurfaceView.setLayoutParams(params);
    }

    public Size getScreenSize() {
        if (mScreenSize == null) {
            DisplayMetrics metrics = new DisplayMetrics();
            getWindowManager().getDefaultDisplay().getMetrics(metrics);
            mScreenSize = new Size(metrics.widthPixels, metrics.heightPixels);
        }
        return mScreenSize;
    }

    /** 把drawable解码为RGBA数据并作为LUT/字符映射纹理传给渲染器。 */
    public void loadRGBAImage(int resId, int index) {
        try (InputStream in = getResources().openRawResource(resId)) {
            Bitmap bitmap = BitmapFactory.decodeStream(in);
            if (bitmap == null) {
                return;
            }
            ByteBuffer buffer = ByteBuffer.allocate(bitmap.getByteCount());
            bitmap.copyPixelsToBuffer(buffer);
            mPreviewRenderer.loadLut(index, IMAGE_FORMAT_RGBA, bitmap.getWidth(), bitmap.getHeight(), buffer.array());
            bitmap.recycle();
        } catch (IOException e) {
            e.printStackTrace();
        }
    }
}
