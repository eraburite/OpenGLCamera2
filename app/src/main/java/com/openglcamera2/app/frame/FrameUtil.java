package com.openglcamera2.app.frame;

import android.os.Environment;
import android.util.Log;
import android.util.Size;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** I420 裸帧在外部存储上的读写工具。 */
public final class FrameUtil {
    private static final String TAG = "FrameUtil";
    private static final Pattern SIZE_PATTERN = Pattern.compile("[\\d]+[xX]{1}[\\d]+");
    private static String sBaseDirPath;

    private FrameUtil() {
    }

    public static String getBaseDirPath() {
        if (sBaseDirPath == null) {
            File dir = new File(Environment.getExternalStorageDirectory(), "OpenGLCamera2");
            if (dir.exists() || dir.mkdirs()) {
                sBaseDirPath = dir.getAbsolutePath();
            }
        }
        return sBaseDirPath;
    }

    /** 从文件名反解宽高并读取整帧数据。 */
    public static CameraFrame decodeFrame(String filePath) {
        Size size = getImageSize(filePath);
        if (size == null) {
            return null;
        }
        File file = new File(filePath);
        try (FileInputStream in = new FileInputStream(file)) {
            byte[] data = new byte[in.available()];
            if (in.read(data) != data.length) {
                Log.w(TAG, "Incomplete frame file: " + filePath);
            }
            return new CameraFrame(data, size.getWidth(), size.getHeight());
        } catch (IOException e) {
            Log.e(TAG, "decodeFrame failed: " + filePath, e);
            return null;
        }
    }

    /** 以 Img_&lt;时间戳&gt;_&lt;宽&gt;x&lt;高&gt;.I420 命名保存裸帧。 */
    public static String encodeFrame(CameraFrame frame) {
        if (frame.getData() == null || getBaseDirPath() == null) {
            return null;
        }
        String name = "Img_" + System.currentTimeMillis() + "_"
                + frame.getWidth() + "x" + frame.getHeight() + ".I420";
        File file = new File(getBaseDirPath(), name);
        try (FileOutputStream out = new FileOutputStream(file)) {
            out.write(frame.getData());
            return file.getAbsolutePath();
        } catch (IOException e) {
            Log.e(TAG, "encodeFrame failed: " + file.getAbsolutePath(), e);
            return null;
        }
    }

    public static Size getImageSize(String filePath) {
        Matcher matcher = SIZE_PATTERN.matcher(filePath);
        if (matcher.find()) {
            String[] parts = matcher.group().split("[xX]");
            return new Size(Integer.parseInt(parts[0]), Integer.parseInt(parts[1]));
        }
        return null;
    }
}
