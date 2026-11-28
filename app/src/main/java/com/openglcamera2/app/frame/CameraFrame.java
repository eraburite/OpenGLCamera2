package com.openglcamera2.app.frame;

/** 拍照产出的连续 I420 裸帧（数据 + 尺寸），不负责像素格式转换。 */
public final class CameraFrame {
    private final byte[] mData;
    private final int mWidth;
    private final int mHeight;

    public CameraFrame(byte[] data, int width, int height) {
        mData = data;
        mWidth = width;
        mHeight = height;
    }

    public byte[] getData() {
        return mData;
    }

    public int getWidth() {
        return mWidth;
    }

    public int getHeight() {
        return mHeight;
    }
}
