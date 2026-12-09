package ch.plum.acrecomp;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.InputType;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

/**
 * Invisible text target for the Android soft keyboard. The game reads text the Windows way
 * (WM_KEYDOWN + ToUnicode, e.g. the profile name on the first start), so every committed
 * character becomes a Windows key press (with Shift for capitals), Backspace and Enter included.
 * Presses are paced (one every ~80 ms, held ~40 ms): the game inserts one character per frame at
 * its cursor, so a burst within one frame came out reversed.
 */
final class TextSink extends View {
    interface Keys { void key(int vk, boolean down); }
    private final Keys keys;
    private final Handler h = new Handler(Looper.getMainLooper());
    private long next;                       // uptime when the next press may start
    static final long HOLD_MS = 40, GAP_MS = 80;

    TextSink(Context c, Keys keys) {
        super(c);
        this.keys = keys;
        setFocusable(true);
        setFocusableInTouchMode(true);
    }

    @Override public boolean onCheckIsTextEditor() { return true; }

    @Override public InputConnection onCreateInputConnection(EditorInfo out) {
        out.inputType = InputType.TYPE_CLASS_TEXT
                | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
                | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
        out.imeOptions = EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN;
        return new BaseInputConnection(this, false) {
            private String composing = "";

            private void replaceComposing(CharSequence text) {
                StringBuilder sb = new StringBuilder();
                if (text != null) {
                    for (int i = 0; i < text.length(); i++) {
                        char ch = text.charAt(i);
                        if (isTypable(ch)) sb.append(ch);
                    }
                }
                String next = sb.toString();
                int p = 0;
                int lim = Math.min(composing.length(), next.length());
                while (p < lim && composing.charAt(p) == next.charAt(p)) p++;
                for (int i = p; i < composing.length(); i++) tap(0x08);
                for (int i = p; i < next.length(); i++) type(next.charAt(i));
                composing = next;
            }

            @Override public boolean setComposingText(CharSequence text, int pos) {
                replaceComposing(text);
                return true;
            }
            @Override public boolean finishComposingText() {
                composing = "";
                return true;
            }
            @Override public boolean commitText(CharSequence text, int pos) {
                replaceComposing(text);
                composing = "";
                return true;
            }
            @Override public boolean deleteSurroundingText(int before, int after) {
                int n = Math.max(1, before);
                if (!composing.isEmpty()) {
                    int drop = Math.min(n, composing.length());
                    composing = composing.substring(0, composing.length() - drop);
                }
                for (int i = 0; i < n; i++) tap(0x08);
                return true;
            }
            @Override public boolean performEditorAction(int action) {
                composing = "";
                tap(0x0D);
                return true;
            }
            @Override public boolean sendKeyEvent(KeyEvent e) {
                if (e.getAction() != KeyEvent.ACTION_DOWN) return true;
                if (e.getKeyCode() == KeyEvent.KEYCODE_DEL) {
                    if (!composing.isEmpty()) composing = composing.substring(0, composing.length() - 1);
                    tap(0x08);
                } else if (e.getKeyCode() == KeyEvent.KEYCODE_ENTER) {
                    composing = "";
                    tap(0x0D);
                } else if (e.getUnicodeChar() != 0) {
                    composing = "";
                    type((char) e.getUnicodeChar());
                }
                return true;
            }
        };
    }

    private void at(long t, int vk, boolean down) { h.postAtTime(() -> keys.key(vk, down), t); }
    private void press(int vk, boolean shift) {
        long t = Math.max(SystemClock.uptimeMillis(), next);
        if (shift) at(t, 0x10, true);
        at(t + 5, vk, true);
        at(t + 5 + HOLD_MS, vk, false);
        if (shift) at(t + 10 + HOLD_MS, 0x10, false);
        next = t + GAP_MS;
    }
    private void tap(int vk) { press(vk, false); }

    private static boolean isTypable(char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')
                || ch == ' ' || ch == '-' || ch == '_' || ch == '.';
    }

    private void type(char ch) {
        int vk = 0; boolean shift = false;
        if (ch >= 'a' && ch <= 'z') vk = 'A' + (ch - 'a');
        else if (ch >= 'A' && ch <= 'Z') { vk = ch; shift = true; }
        else if (ch >= '0' && ch <= '9') vk = ch;
        else if (ch == ' ') vk = 0x20;
        else if (ch == '-') vk = 0xBD;
        else if (ch == '_') { vk = 0xBD; shift = true; }
        else if (ch == '.') vk = 0xBE;
        if (vk == 0) return;
        press(vk, shift);
    }

    void toggle() {
        InputMethodManager imm = (InputMethodManager) getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
        if (imm == null) return;
        if (isFocused() && imm.isActive(this)) {
            imm.hideSoftInputFromWindow(getWindowToken(), 0);
            clearFocus();
        } else {
            requestFocus();
            post(() -> {
                if (isFocused()) imm.showSoftInput(this, InputMethodManager.SHOW_IMPLICIT);
            });
        }
    }
}
