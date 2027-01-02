package com.ichorframework;

import android.app.Activity;
import android.app.NativeActivity;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;
import java.io.ByteArrayOutputStream;
import java.io.FileNotFoundException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.LinkedHashSet;
import java.util.Map;

/**
 * The activity of an app. It only exists for the system's file dialogs, whose answer no C code can
 * receive. android.c calls ask and has done. After a change, run make-dex.sh in this folder.
 */
public final class IchorActivity extends NativeActivity {
    private static final int FIRST = 0x1C00, MOST = 64 << 20;
    private static final int DONE = 200, CANCELLED = 204;

    private static final class Call {
        long answer;
        boolean save;
        byte[] body;
    }

    private final Map<Integer, Call> calls = new HashMap<>();
    private int turns;

    /** Answers a call. Each number of an answer may be used once. */
    private static native void done(long answer, int status, byte[] name, byte[] body, byte[] error);

    private static byte[] bytes(String s) {
        return (s == null ? "" : s).getBytes(StandardCharsets.UTF_8);
    }

    private static void failed(long answer, Throwable why) {
        String text = why.getMessage();
        done(answer, 0, null, null, bytes(text == null || text.isEmpty() ? why.toString() : text));
    }

    private static String typeOf(String extension) {
        String type = MimeTypeMap.getSingleton().getMimeTypeFromExtension(extension.toLowerCase(java.util.Locale.ROOT));
        return type == null ? "application/octet-stream" : type;
    }

    /** Called from C. name has the extensions, one on a line, or the name to offer. */
    void ask(final long answer, final boolean save, byte[] name, final byte[] body) {
        final String text = new String(name, StandardCharsets.UTF_8);
        runOnUiThread(new Runnable() {
            @Override public void run() {
                int code = FIRST + (turns++ & 0xFF);
                try {
                    Intent i = new Intent(save ? Intent.ACTION_CREATE_DOCUMENT : Intent.ACTION_OPEN_DOCUMENT);
                    i.addCategory(Intent.CATEGORY_OPENABLE);
                    if (save) {
                        i.setType(typeOf(text.substring(text.lastIndexOf('.') + 1)));
                        i.putExtra(Intent.EXTRA_TITLE, text);
                    } else {
                        i.setType("*/*");
                        LinkedHashSet<String> types = new LinkedHashSet<>();
                        for (String e : text.split("\n")) if (!e.isEmpty()) types.add(typeOf(e));
                        if (!types.isEmpty()) i.putExtra(Intent.EXTRA_MIME_TYPES, types.toArray(new String[0]));
                    }
                    Call c = new Call();
                    c.answer = answer;
                    c.save = save;
                    c.body = body;
                    calls.put(code, c);
                    startActivityForResult(i, code);
                } catch (RuntimeException e) {
                    calls.remove(code);
                    failed(answer, e);
                }
            }
        });
    }

    @Override protected void onActivityResult(int code, int result, Intent data) {
        final Call c = calls.remove(code);
        if (c == null) {
            super.onActivityResult(code, result, data);
            return;
        }
        final Uri uri = result == Activity.RESULT_OK && data != null ? data.getData() : null;
        if (uri == null) {
            done(c.answer, CANCELLED, null, null, null);
            return;
        }
        // A document can be on a server, so not on this thread.
        new Thread(new Runnable() {
            @Override public void run() {
                try {
                    byte[] got = c.save ? write(uri, c.body) : read(uri);
                    done(c.answer, DONE, bytes(nameOf(uri)), got, null);
                } catch (Exception e) {
                    failed(c.answer, e);
                } catch (OutOfMemoryError e) {
                    failed(c.answer, e);
                }
            }
        }).start();
    }

    private byte[] write(Uri uri, byte[] body) throws Exception {
        OutputStream out = getContentResolver().openOutputStream(uri, "wt");
        if (out == null) throw new FileNotFoundException("the file could not be written");
        try {
            out.write(body);
        } finally {
            out.close();
        }
        return null;
    }

    private byte[] read(Uri uri) throws Exception {
        InputStream in = getContentResolver().openInputStream(uri);
        if (in == null) throw new FileNotFoundException("the file could not be read");
        try {
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] part = new byte[65536];
            for (int n; (n = in.read(part)) > 0;) {
                if (all.size() + n > MOST) throw new java.io.IOException("the file is larger than 64 MB");
                all.write(part, 0, n);
            }
            return all.toByteArray();
        } finally {
            in.close();
        }
    }

    private String nameOf(Uri uri) {
        try {
            Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null);
            if (c != null) {
                try {
                    if (c.moveToFirst() && c.getString(0) != null) return c.getString(0);
                } finally {
                    c.close();
                }
            }
        } catch (RuntimeException e) {
            // Some have no name to tell.
        }
        String last = uri.getLastPathSegment();
        return last == null ? "" : last;
    }
}
