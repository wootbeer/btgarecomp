package io.github.wootbeer.btgarecomp;

import android.annotation.SuppressLint;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.PixelFormat;
import android.graphics.PorterDuff;
import android.graphics.RectF;
import android.os.Handler;
import android.os.Looper;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

/**
 * The on-screen touch controls, laid over the game's surface. The controls themselves (layout, touch
 * handling, the N64 buttons they press, their settings on the game's General tab) live in native code,
 * src/android/touch_controls.cpp on top of descore's touch module; this view forwards touches to it and
 * draws the shapes it reports, the same flat translucent gray as descore's GL drawing.
 *
 * Shown only while a match takes input (not on the launcher or under the game's own menus), and hidden
 * while a gamepad is in use: any gamepad input hides them, touching the screen brings them back. A touch
 * that misses every control goes on to the game beneath, for its menus.
 *
 * A SurfaceView of its own, layered just above the game's (setZOrderMediaOverlay), rather than a plain
 * view: a drawing view over SDL's SurfaceView makes the window composite over the whole game, and its
 * navigation bar backdrop then showed as a black strip across the bottom.
 *
 * Netplay's CHAT button is drawn and handled here too, for the same reason: left of MENU at the top,
 * while the chat can open (the game says where, src/android/touch_controls.cpp), with a gamepad in
 * use as well. A tap opens the chat line with the on-screen keyboard.
 */
public class TouchControlsView extends SurfaceView implements SurfaceHolder.Callback {
    private static final int FLOATS_PER_SHAPE = 7;
    private static final int POLL_MS = 250;
    /** The top and bottom strips where system swipes start; a touch there doesn't bring the controls back. */
    private static final float SYSTEM_EDGE_DP = 48.0f;

    /** Called when the MENU control is tapped. */
    interface MenuListener {
        void onMenuRequested();
    }

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint label = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float[] shapes = new float[FLOATS_PER_SHAPE * 64];
    private final String[] labels = new String[32];
    private MenuListener menuListener;

    private boolean active;
    private boolean gameStarted;
    private boolean gamepadInUse;
    private boolean laidOut;
    private boolean surfaceReady;

    private final Paint chatFill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint chatRing = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint chatText = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final float[] chatPlace = new float[4];
    private final RectF chatRect = new RectF();
    /** The CHAT button: 0 hidden, 1 the chat can open, 2 it's open. */
    private int chatState;
    /** The pointer pressing CHAT, or -1. */
    private int chatPointer = -1;

    private final Runnable poll = new Runnable() {
        @Override
        public void run() {
            int state = nativePoll();
            boolean nowActive = (state & 1) != 0;
            gameStarted = (state & 4) != 0;
            if ((state & 2) != 0) {
                relayout();
            }
            boolean changed = false;
            if (nowActive != active) {
                active = nowActive;
                changed = true;
            }
            int nowChat = nativeChatButton(chatPlace);
            if (nowChat != chatState) {
                chatState = nowChat;
                chatPointer = -1;
                changed = true;
            }
            if (changed) {
                redraw();
            }
            handler.postDelayed(this, POLL_MS);
        }
    };

    public TouchControlsView(Context context) {
        super(context);
        getHolder().setFormat(PixelFormat.TRANSLUCENT);
        getHolder().addCallback(this);
        setZOrderMediaOverlay(true);
        fill.setStyle(Paint.Style.FILL);
        label.setTextAlign(Paint.Align.CENTER);
        label.setFakeBoldText(true);
        chatFill.setStyle(Paint.Style.FILL);
        chatRing.setStyle(Paint.Style.STROKE);
        chatRing.setStrokeWidth(Math.max(1.5f, 2.0f * getResources().getDisplayMetrics().density));
        chatText.setTextAlign(Paint.Align.CENTER);
        chatText.setFakeBoldText(true);
    }

    void setMenuListener(MenuListener listener) {
        menuListener = listener;
    }

    /** Whether the game itself is running (past the launcher). */
    boolean isGameStarted() {
        return gameStarted;
    }

    /** A gamepad was used (true), or the screen was touched (false). */
    void setGamepadInUse(boolean inUse) {
        if (inUse == gamepadInUse) {
            return;
        }
        gamepadInUse = inUse;
        nativeSetGamepadConnected(inUse);
        redraw();
    }

    private void relayout() {
        if (getWidth() <= 0 || getHeight() <= 0) {
            return;
        }
        nativeLayout(getWidth(), getHeight(), getResources().getDisplayMetrics().density);
        if (!laidOut) {
            laidOut = true;
            nativeSetGamepadConnected(gamepadInUse);
        }
        redraw();
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        handler.post(poll);
    }

    @Override
    protected void onDetachedFromWindow() {
        handler.removeCallbacks(poll);
        super.onDetachedFromWindow();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        relayout();
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        surfaceReady = true;
        redraw();
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        redraw();
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        surfaceReady = false;
    }

    /** Draws the controls into this view's surface (cleared when they are hidden). */
    private void redraw() {
        if (!surfaceReady) {
            return;
        }
        Canvas canvas = getHolder().lockCanvas();
        if (canvas == null) {
            return;
        }
        try {
            canvas.drawColor(0, PorterDuff.Mode.CLEAR);
            if (active && laidOut) {
                drawControls(canvas);
            }
            if (chatState != 0 && laidOut) {
                drawChatButton(canvas);
            }
        } finally {
            getHolder().unlockCanvasAndPost(canvas);
        }
    }

    private void drawControls(Canvas canvas) {
        int count = nativeGetShapes(shapes);
        for (int i = 0; i < count; i++) {
            int o = i * FLOATS_PER_SHAPE;
            int kind = (int) shapes[o];
            int button = (int) shapes[o + 1];
            float x = shapes[o + 2], y = shapes[o + 3], w = shapes[o + 4], h = shapes[o + 5];
            float alpha = shapes[o + 6];
            fill.setARGB(Math.round(alpha * 255), 179, 179, 179);
            if (kind == 1) {
                canvas.drawCircle(x, y, w, fill);
                continue;
            }
            canvas.drawRect(x, y, x + w, y + h, fill);
            if (button >= 0 && button < labels.length) {
                if (labels[button] == null) {
                    labels[button] = nativeButtonLabel(button);
                }
                label.setARGB(Math.round(Math.min(1.0f, alpha * 2.0f) * 255), 255, 255, 255);
                label.setTextSize(Math.min(h * 0.45f, w * 0.3f));
                canvas.drawText(labels[button], x + w * 0.5f,
                        y + h * 0.5f - (label.descent() + label.ascent()) * 0.5f, label);
            }
        }
    }

    private void drawChatButton(Canvas canvas) {
        chatRect.set(chatPlace[0], chatPlace[1], chatPlace[0] + chatPlace[2], chatPlace[1] + chatPlace[3]);
        float radius = chatRect.height() * 0.5f;
        chatFill.setARGB(chatPointer != -1 ? 170 : 100, 0, 0, 0);
        chatRing.setARGB(200, 255, 255, 255);
        chatText.setARGB(230, 255, 255, 255);
        chatText.setTextSize(chatRect.height() * 0.45f);
        canvas.drawRoundRect(chatRect, radius, radius, chatFill);
        canvas.drawRoundRect(chatRect, radius, radius, chatRing);
        canvas.drawText("CHAT", chatRect.centerX(),
                chatRect.centerY() - (chatText.descent() + chatText.ascent()) * 0.5f, chatText);
    }

    /** Whether (x, y) is on the CHAT button, with a little room around it. */
    private boolean onChatButton(float x, float y) {
        if (chatState == 0 || !laidOut) {
            return false;
        }
        float slop = 8.0f * getResources().getDisplayMetrics().density;
        return x >= chatPlace[0] - slop && x <= chatPlace[0] + chatPlace[2] + slop
                && y >= chatPlace[1] - slop && y <= chatPlace[1] + chatPlace[3] + slop;
    }

    /**
     * A touch on the CHAT button: pressed on its down, opens the chat on its up (if still on it).
     * Returns whether the event was the button's.
     */
    private boolean handleChatTouch(MotionEvent event) {
        int action = event.getActionMasked();
        int index = event.getActionIndex();
        if (action == MotionEvent.ACTION_DOWN) {
            chatPointer = -1; // a new gesture: nothing of the last one is still down
        }
        if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
            if (chatPointer == -1 && onChatButton(event.getX(index), event.getY(index))) {
                chatPointer = event.getPointerId(index);
                redraw();
                return true;
            }
            return false;
        }
        if (chatPointer == -1) {
            return false;
        }
        if (action == MotionEvent.ACTION_CANCEL) {
            chatPointer = -1;
            redraw();
            return false; // the controls let go of theirs too
        }
        if ((action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)
                && event.getPointerId(index) == chatPointer) {
            chatPointer = -1;
            if (onChatButton(event.getX(index), event.getY(index))) {
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                nativeOpenChat();
            }
            redraw();
            return true;
        }
        return false;
    }

    /** The window lost focus: nothing more of a touch held now comes here, so let go of it all. */
    void releaseForFocusLoss() {
        nativeReleaseAll();
        chatPointer = -1;
        redraw();
    }

    @SuppressLint("ClickableViewAccessibility")
    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (handleChatTouch(event)) {
            return true;
        }
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            if (!active || !laidOut) {
                return false;
            }
            if (gamepadInUse) {
                // Hidden for a gamepad: a touch brings them back, but not one from the top or bottom edge,
                // where the system's own swipes (status bar, navigation) start.
                float edge = SYSTEM_EDGE_DP * getResources().getDisplayMetrics().density;
                if (event.getY() < edge || event.getY() > getHeight() - edge) {
                    return false;
                }
            }
            setGamepadInUse(false);
            if (!nativeHitTest(event.getX(), event.getY())) {
                return false; // to the game beneath
            }
        }

        boolean menu = false;
        if (action == MotionEvent.ACTION_CANCEL) {
            for (int i = 0; i < event.getPointerCount(); i++) {
                nativeTouch(MotionEvent.ACTION_UP, event.getPointerId(i), event.getX(i), event.getY(i));
            }
        } else {
            int first = (action == MotionEvent.ACTION_POINTER_DOWN
                    || action == MotionEvent.ACTION_POINTER_UP) ? event.getActionIndex() : 0;
            int count = (action == MotionEvent.ACTION_MOVE) ? event.getPointerCount() : 1;
            for (int i = first; i < count + first; i++) {
                if (event.getPointerId(i) == chatPointer) {
                    continue; // CHAT's: kept from the controls (a drag would slide onto them)
                }
                menu |= (nativeTouch(action, event.getPointerId(i), event.getX(i), event.getY(i)) & 2) != 0;
            }
        }
        redraw();
        if (menu && menuListener != null) {
            menuListener.onMenuRequested();
        }
        return true;
    }

    private static native void nativeLayout(int width, int height, float density);
    private static native int nativeTouch(int action, int pointerId, float x, float y);
    private static native boolean nativeHitTest(float x, float y);
    private static native void nativeSetGamepadConnected(boolean connected);
    private static native int nativeGetShapes(float[] out);
    private static native String nativeButtonLabel(int button);
    private static native int nativePoll();
    private static native int nativeChatButton(float[] out);
    private static native void nativeOpenChat();
    private static native void nativeReleaseAll();
}
