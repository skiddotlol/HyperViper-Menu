package com.hyperviper.launcher;

import android.animation.ArgbEvaluator;
import android.animation.ObjectAnimator;
import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.text.InputType;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

final class Ui {
    static final int CARD = 0xCC180E28, LINE = 0xFF33214D, TEXT = 0xFFF3EAFF, DIM = 0xFFA997C4, PURPLE = 0xFF8C28E6,
            DEEP = 0xFF5B12A8, OFF = 0xFF3A1466, OFF_DEEP = 0xFF260B47, FIELD = 0xFF1B0F29, OFF_TEXT = 0xFF8F74B5, RED = 0xFFFF3B4E,
            GREEN = 0xFF2EE66B, AMBER = 0xFFFFB020;
    static final int FILL = ViewGroup.LayoutParams.MATCH_PARENT, WRAP = ViewGroup.LayoutParams.WRAP_CONTENT;

    private Ui() {}

    static int dp(Context c, float v) {
        return Math.round(v * c.getResources().getDisplayMetrics().density);
    }

    static TextView text(Context c, String s, float size, int color, boolean bold) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
        return t;
    }

    static GradientDrawable box(Context c, float radius, int... colors) {
        GradientDrawable d = colors.length == 1 ? new GradientDrawable()
                : new GradientDrawable(GradientDrawable.Orientation.TL_BR, colors);
        if (colors.length == 1) d.setColor(colors[0]);
        d.setCornerRadius(dp(c, radius));
        return d;
    }

    static LinearLayout column(Context c) {
        LinearLayout l = new LinearLayout(c);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    static LinearLayout row(Context c) {
        LinearLayout l = new LinearLayout(c);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    static LinearLayout card(Context c) {
        LinearLayout l = column(c);
        GradientDrawable d = box(c, 18, CARD);
        d.setStroke(dp(c, 1), LINE);
        l.setBackground(d);
        l.setPadding(dp(c, 22), dp(c, 18), dp(c, 22), dp(c, 18));
        return l;
    }

    static LinearLayout.LayoutParams size(Context c, int w, int h, int top) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, h);
        p.topMargin = dp(c, top);
        return p;
    }

    static void springy(View v) {
        v.setOnTouchListener((view, e) -> {
            int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN && view.isEnabled()) view.animate().scaleX(0.96f).scaleY(0.96f).setDuration(90);
            if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) view.animate().scaleX(1).scaleY(1).setDuration(160);
            return false;
        });
    }

    static TextView button(Context c, String label, Runnable action) {
        TextView b = text(c, label, 15, TEXT, true);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(c, 22), dp(c, 12), dp(c, 22), dp(c, 12));
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40FFFFFF), box(c, 14, 0xFF3B2160), null));
        b.setOnClickListener(v -> action.run());
        springy(b);
        return b;
    }

    static EditText input(Context c, String hint, String value) {
        EditText e = new EditText(c);
        e.setSingleLine();
        e.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        e.setHint(hint);
        e.setText(value);
        e.setTextColor(TEXT);
        e.setHintTextColor(OFF_TEXT);
        e.setTextSize(15);
        e.setBackground(box(c, 12, FIELD));
        e.setPadding(dp(c, 14), dp(c, 11), dp(c, 14), dp(c, 11));
        return e;
    }

    static final class Light extends FrameLayout {
        private final View dot, ring;
        private int color = AMBER;

        Light(Context c) {
            super(c);
            ring = new View(c);
            dot = new View(c);
            int box = dp(c, 34), size = dp(c, 16);
            addView(ring, new LayoutParams(size, size, Gravity.CENTER));
            addView(dot, new LayoutParams(size, size, Gravity.CENTER));
            setMinimumWidth(box);
            setMinimumHeight(box);
            paint(color);
            ValueAnimator a = ValueAnimator.ofFloat(0, 1).setDuration(1600);
            a.setRepeatCount(ValueAnimator.INFINITE);
            a.addUpdateListener(x -> {
                float t = (float) x.getAnimatedValue();
                ring.setScaleX(1 + t);
                ring.setScaleY(1 + t);
                ring.setAlpha(0.5f * (1 - t));
            });
            a.start();
        }

        private void paint(int c) {
            for (View v : new View[] {dot, ring}) {
                GradientDrawable d = new GradientDrawable();
                d.setShape(GradientDrawable.OVAL);
                d.setColor(c);
                v.setBackground(d);
            }
        }

        void show(int to) {
            if (to == color) return;
            ValueAnimator a = ValueAnimator.ofObject(new ArgbEvaluator(), color, to).setDuration(300);
            a.addUpdateListener(x -> paint((int) x.getAnimatedValue()));
            a.start();
            color = to;
        }
    }

    static final class LaunchButton extends TextView {
        private final ObjectAnimator breathe = ObjectAnimator.ofFloat(this, "translationZ", 0, dp(getContext(), 18));
        private boolean ready;

        LaunchButton(Context c) {
            super(c);
            setText("Launch");
            setTextSize(30);
            setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
            setGravity(Gravity.CENTER);
            setOutlineSpotShadowColor(0xFFB046FF);
            setOutlineAmbientShadowColor(0xFFB046FF);
            breathe.setDuration(1300);
            breathe.setRepeatCount(ValueAnimator.INFINITE);
            breathe.setRepeatMode(ValueAnimator.REVERSE);
            springy(this);
            paint(0);
            setEnabled(false);
        }

        private void paint(float t) {
            ArgbEvaluator mix = new ArgbEvaluator();
            GradientDrawable d = box(getContext(), 26, (int) mix.evaluate(t, OFF, PURPLE), (int) mix.evaluate(t, OFF_DEEP, DEEP));
            d.setStroke(dp(getContext(), 1), (int) mix.evaluate(t, LINE, 0xFFC27BFF));
            setBackground(new RippleDrawable(ColorStateList.valueOf(0x50FFFFFF), d, null));
            setTextColor((int) mix.evaluate(t, OFF_TEXT, Color.WHITE));
        }

        void setReady(boolean on) {
            if (on == ready) return;
            ready = on;
            setEnabled(on);
            ValueAnimator a = ValueAnimator.ofFloat(on ? 0 : 1, on ? 1 : 0).setDuration(350);
            a.addUpdateListener(x -> paint((float) x.getAnimatedValue()));
            a.start();
            if (on) breathe.start();
            else {
                breathe.cancel();
                setTranslationZ(0);
            }
        }
    }
}
