package com.openglcamera2.app;

import android.os.Bundle;
import android.os.Environment;
import android.util.Log;
import android.util.Size;
import android.view.WindowManager;
import android.widget.RelativeLayout;
import android.widget.Toast;

import androidx.annotation.Nullable;

import com.openglcamera2.app.frame.CameraFrame;
import com.openglcamera2.app.frame.FrameUtil;
import com.openglcamera2.app.gesture.MyGestureListener;
import com.openglcamera2.app.render.CameraPreviewRenderer;

import java.io.File;
import java.text.SimpleDateFormat;
import java.util.GregorianCalendar;
import java.util.Locale;

import static com.openglcamera2.core.render.RenderConstants.ASCII_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.IMAGE_FORMAT_I420;
import static com.openglcamera2.core.render.RenderConstants.LUT_A_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.LUT_B_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.LUT_C_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.LUT_D_SHADER_SLOT;
import static com.openglcamera2.core.render.RenderConstants.SHADER_SLOT_COUNT;

/** 拍照后的静态图片编辑页：复用同一渲染管线并导出 JPEG。 */
public class ImageActivity extends BaseRenderActivity implements CameraPreviewRenderer.CaptureCallback {
    private static final String TAG = "ImageActivity";
    private static final SimpleDateFormat DATE_TIME_FORMAT = new SimpleDateFormat("yyyy-MM-dd-HH-mm-ss", Locale.US);
    private static final String RESULT_IMG_DIR = "OpenGLCamera2";
    private RelativeLayout mSurfaceViewRoot;
    private CameraFrame mCameraFrame;
    private volatile boolean mCaptureReady = true;

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN,
                WindowManager.LayoutParams.FLAG_FULLSCREEN);
        setContentView(R.layout.activity_image);

        mSurfaceViewRoot = (RelativeLayout) findViewById(R.id.surface_root);

        RelativeLayout.LayoutParams p = new RelativeLayout.LayoutParams(RelativeLayout.LayoutParams.MATCH_PARENT,
                RelativeLayout.LayoutParams.MATCH_PARENT);
        mSurfaceViewRoot.addView(mGLSurfaceView, p);

        mPreviewRenderer.init(mGLSurfaceView);
        mPreviewRenderer.setCaptureCallback(this);
        mPreviewRenderer.loadShader(mCurrentShaderIndex, getResources());
        String path = getIntent().getStringExtra("img_path");
        String camera_id = getIntent().getStringExtra("img_ort");
        Log.d(TAG, "onCreate() called with: path = [" + path + "]");
        mCameraFrame = FrameUtil.decodeFrame(path);
        updateTransformMatrix(camera_id);

    }

    @Override
    protected void onResume() {
        super.onResume();
        if (mCameraFrame != null) {
            mPreviewRenderer.submitFrame(IMAGE_FORMAT_I420, mCameraFrame.getData(), mCameraFrame.getWidth(), mCameraFrame.getHeight());
            updateGLSurfaceViewSize(new Size(mCameraFrame.getWidth(), mCameraFrame.getHeight()));
            mPreviewRenderer.requestRender();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        mPreviewRenderer.release();
    }

    @Override
    public void onSwipe(MyGestureListener.SwipeDirection direction) {
        Log.d(TAG, "onSwipe() called with: direction = [" + direction + "]");
        switch (direction) {
            case SWIPE_UP:
                break;
            case SWIPE_DOWN:
                break;
            case SWIPE_RIGHT:
                mCurrentShaderIndex++;
                mCurrentShaderIndex = mCurrentShaderIndex % SHADER_SLOT_COUNT;
                switch (mCurrentShaderIndex) {
                    case LUT_A_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_a, 0);
                        break;
                    case LUT_B_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_b, 0);
                        break;
                    case LUT_C_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_c, 0);
                        break;
                    case LUT_D_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_d, 0);
                        break;
                    case ASCII_SHADER_SLOT:
                        loadRGBAImage(R.drawable.ascii_mapping, ASCII_SHADER_SLOT);
                        break;
                    default:
                }

                if (LUT_A_SHADER_SLOT <= mCurrentShaderIndex && mCurrentShaderIndex <= LUT_D_SHADER_SLOT) {
                    mPreviewRenderer.loadShader(LUT_A_SHADER_SLOT, getResources());
                } else {
                    mPreviewRenderer.loadShader(mCurrentShaderIndex, getResources());
                }

                //mPreviewRenderer.setParam(PARAM_SET_SHADER_INDEX, mCurrentShaderIndex);
                if(mCaptureReady) {
                    mCaptureReady = false;
                    mPreviewRenderer.requestCapture(new Size(mCameraFrame.getHeight(),mCameraFrame.getWidth()), getResultImgFile(".jpg").getPath());
                }
                mPreviewRenderer.requestRender();
                break;
            case SWIPE_LEFT:
                mCurrentShaderIndex--;
                if (mCurrentShaderIndex < 0) {
                    mCurrentShaderIndex += SHADER_SLOT_COUNT;
                }
                switch (mCurrentShaderIndex) {
                    case LUT_A_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_a, 0);
                        break;
                    case LUT_B_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_b, 0);
                        break;
                    case LUT_C_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_c, 0);
                        break;
                    case LUT_D_SHADER_SLOT:
                        loadRGBAImage(R.drawable.lut_d, 0);
                        break;
                    case ASCII_SHADER_SLOT:
                        loadRGBAImage(R.drawable.ascii_mapping, ASCII_SHADER_SLOT);
                        break;
                    default:
                }
                if (LUT_A_SHADER_SLOT <= mCurrentShaderIndex && mCurrentShaderIndex <= LUT_D_SHADER_SLOT) {
                    mPreviewRenderer.loadShader(LUT_A_SHADER_SLOT, getResources());
                } else {
                    mPreviewRenderer.loadShader(mCurrentShaderIndex, getResources());
                }
                //mPreviewRenderer.setParam(PARAM_SET_SHADER_INDEX, mCurrentShaderIndex);
                if(mCaptureReady) {
                    mCaptureReady = false;
                    mPreviewRenderer.requestCapture(new Size(mCameraFrame.getHeight(),mCameraFrame.getWidth()), getResultImgFile(".jpg").getPath());
                }
                mPreviewRenderer.requestRender();
                break;
            default:
                break;
        }
    }

    public static final File getResultImgFile(final String ext) {
        final File dir = new File(Environment.getExternalStorageDirectory(), RESULT_IMG_DIR);
        Log.d(TAG, "path=" + dir.toString());
        dir.mkdirs();
        if (dir.canWrite()) {
            return new File(dir, getDateTimeString() + ext);
        }
        return null;
    }

    private static final String getDateTimeString() {
        final GregorianCalendar now = new GregorianCalendar();
        return DATE_TIME_FORMAT.format(now.getTime());
    }

    @Override
    public void onCaptureSaved(final String imgPath) {
        mCaptureReady = true;
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Toast.makeText(ImageActivity.this, "Save result image to path:" + imgPath, Toast.LENGTH_SHORT).show();
            }
        });
    }
}
