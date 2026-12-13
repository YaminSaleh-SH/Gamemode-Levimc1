package com.levimod;

import android.app.Activity;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.drawable.BitmapDrawable;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.Toast;

import java.lang.reflect.Field;
import java.util.Map;

public class Overlay implements Runnable, View.OnClickListener {
    static native void nativeToggle();

    private final Activity act;
    private final byte[] icon;
    private static boolean added = false;

    Overlay(Activity a, byte[] i) { act = a; icon = i; }

    public static void start(byte[] icon) {
        try {
            Class<?> at = Class.forName("android.app.ActivityThread");
            Object cur = at.getMethod("currentActivityThread").invoke(null);
            Field f = at.getDeclaredField("mActivities");
            f.setAccessible(true);
            Map<?, ?> m = (Map<?, ?>) f.get(cur);
            for (Object rec : m.values()) {
                Field af = rec.getClass().getDeclaredField("activity");
                af.setAccessible(true);
                Activity a = (Activity) af.get(rec);
                if (a != null) {
                    new Handler(Looper.getMainLooper()).post(new Overlay(a, icon));
                    return;
                }
            }
            Log.e("GMToggle", "No activity found");
        } catch (Throwable t) {
            Log.e("GMToggle", "start failed", t);
        }
    }

    @Override
    public void run() {
        if (added) return;
        try {
            ViewGroup root = (ViewGroup) act.getWindow().getDecorView();
            Bitmap bmp = BitmapFactory.decodeByteArray(icon, 0, icon.length);
            BitmapDrawable bd = new BitmapDrawable(act.getResources(), bmp);
            bd.setFilterBitmap(false); // keep pixel-art sharp
            ImageView v = new ImageView(act);
            v.setImageDrawable(bd);
            v.setScaleType(ImageView.ScaleType.FIT_XY);
            v.setOnClickListener(this);
            float d = act.getResources().getDisplayMetrics().density;
            int size = (int) (44 * d);
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(size, size, Gravity.TOP | Gravity.END);
            lp.topMargin = (int) (8 * d);
            lp.rightMargin = (int) (110 * d);
            root.addView(v, lp);
            added = true;
        } catch (Throwable t) {
            Log.e("GMToggle", "overlay failed", t);
        }
    }

    @Override
    public void onClick(View v) {
        nativeToggle();
        Toast.makeText(act, "Switching game mode...", Toast.LENGTH_SHORT).show();
    }
}
