package com.filecia.samuraiwarriors;

import android.Manifest;
import android.app.AlertDialog;
import android.app.ProgressDialog;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.provider.Settings;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.Toast;

import java.io.BufferedInputStream;
import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLControllerManager;

// SDL's activity running libmain.so. The game goes in a SamuraiWarriors folder on the phone's storage
// (/storage/emulated/0/DW5) or at the top of an SD card. Reading it needs all files access, a special access Android
// grants on a settings page of its own, never among the app's ordinary permissions. This asks for it, and says where
// the game goes, each time the app comes back without them; the game itself waits and starts as soon as it finds the
// files.
public class SWActivity extends SDLActivity {
    static final String SHARED = "SamuraiWarriors";

    private static SWActivity current;  // for the toasts the game's threads ask for
    private AlertDialog dialog;
    private SettingsDialog settings;
    private TouchControls controls;
    private boolean notNow;  // the player turned the access down this run

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        current = this;
        fillDisplay();
        // the controls over the game's surface, taking every touch on it
        if (mLayout != null) {
            controls = new TouchControls(this);
            mLayout.addView(controls, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));
        }
        File own = getExternalFilesDir(null);
        if (own != null) new File(own, "assets").mkdirs();
    }

    @Override
    protected void onDestroy() {
        if (current == this) current = null;
        if (editor != null) editor.hide();
        super.onDestroy();
    }

    // native/host.cpp's ShowError: a toast, from the game's thread
    public static void showToast(String text) {
        SWActivity a = current;
        if (a == null || text == null) return;
        a.runOnUiThread(() -> Toast.makeText(a, text, Toast.LENGTH_LONG).show());
    }

    // A controller some phones' game services pass on as a virtual device (MIUI's took a DualShock 4 on a Redmi
    // Note 8 Pro): SDL sees no controller in it and drops its input, so the game never learns it is there and the
    // on-screen controls never give way to it. Its buttons and sticks go to the game as port 0's here
    // (native/loose.cpp); a controller SDL has goes its own way as before.
    private static native void nativeLooseKey(int keyCode, boolean down);
    private static native void nativeLooseAxes(float lx, float ly, float rx, float ry, float lt, float rt, float hx,
                                               float hy);
    private static native void nativeLooseRelease();

    // native/settings_bridge.cpp: the panel's values, a change to one of them, and the layout editor's way in
    static native int[] nativeSettings();
    static native void nativeSettingsSet(int key, int value, boolean commit);
    static native void nativeSettingsDefaults();
    static native boolean[] nativeCheats();
    static native void nativeCheatSet(int index, boolean on);

    private LayoutEditor editor;

    // the panel's MOVE CONTROLS: it closes, the controls stay drawn where they are and a finger moves them; the bar
    // this puts at the bottom of the screen is the editor's Done and Reset
    public void beginLayoutEdit() {
        if (controls == null) return;
        if (editor == null) editor = new LayoutEditor(this, controls);
        editor.show();
        controls.beginEdit(editor);
        hideSystemBars();
    }

    // the gear (TouchControls): the settings panel over the game, which keeps running behind it
    void showSettings() {
        if (settings != null && settings.isShowing()) return;
        settings = new SettingsDialog(this);
        settings.setOnDismissListener(d -> {
            settings = null;
            hideSystemBars();
        });
        settings.show();
        hideSystemBars();
    }

    // a value in the panel changed: the controls read their opacity and right stick from it, the layout with DEFAULTS
    void settingsChanged() {
        if (controls == null) return;
        controls.reloadSettings();
        controls.reloadLayout();
    }

    // native/touch.cpp, from the game's thread: the settings file is loaded (the controls were made before it was, and
    // read the layout and the panel's values again now), or a controller came or went
    public void controlsSync(boolean pad) {
        runOnUiThread(() -> {
            if (controls == null) return;
            controls.reloadLayout();
            controls.reloadSettings();
            controls.setPad(pad);
        });
    }

    private static boolean loose(InputEvent e, int sources) {
        return (e.getSource() & sources) != 0 && !SDLControllerManager.isDeviceSDLJoystick(e.getDeviceId());
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        boolean pad = KeyEvent.isGamepadButton(e.getKeyCode())
                || (e.getKeyCode() >= KeyEvent.KEYCODE_DPAD_UP && e.getKeyCode() <= KeyEvent.KEYCODE_DPAD_RIGHT);
        if (pad && loose(e, InputDevice.SOURCE_GAMEPAD | InputDevice.SOURCE_JOYSTICK)) {
            if (e.getRepeatCount() == 0) nativeLooseKey(e.getKeyCode(), e.getAction() == KeyEvent.ACTION_DOWN);
            return true;
        }
        return super.dispatchKeyEvent(e);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (loose(e, InputDevice.SOURCE_JOYSTICK) && e.getActionMasked() == MotionEvent.ACTION_MOVE) {
            // the right stick on Z and RZ, the triggers on LTRIGGER and RTRIGGER or BRAKE and GAS, as Android has them
            nativeLooseAxes(e.getAxisValue(MotionEvent.AXIS_X), e.getAxisValue(MotionEvent.AXIS_Y),
                    e.getAxisValue(MotionEvent.AXIS_Z), e.getAxisValue(MotionEvent.AXIS_RZ),
                    Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE)),
                    Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS)),
                    e.getAxisValue(MotionEvent.AXIS_HAT_X), e.getAxisValue(MotionEvent.AXIS_HAT_Y));
            return true;
        }
        return super.dispatchGenericMotionEvent(e);
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
        askForGame();
    }

    @Override
    protected void onPause() {
        nativeLooseRelease();  // its ups go elsewhere while the game is not in front
        if (controls != null) controls.releaseAll();
        super.onPause();
    }

    // the game fills the display, cutout and all: without this a phone with a notch or a camera keeps a black band
    // on the side of it, and the status bar's space stays black above the picture
    @SuppressWarnings("deprecation")
    private void fillDisplay() {
        Window window = getWindow();
        WindowManager.LayoutParams lp = window.getAttributes();
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false);
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        } else {
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }
        window.setAttributes(lp);
        // A swipe brings the bars back for a moment; they are hidden again as soon as the system has laid the window
        // out with them, so the game never keeps a strip of status bar or navigation bar over its picture.
        if (Build.VERSION.SDK_INT >= 30) {
            window.getDecorView().setOnApplyWindowInsetsListener((v, insets) -> {
                if (insets.isVisible(WindowInsets.Type.statusBars())
                        || insets.isVisible(WindowInsets.Type.navigationBars())) {
                    v.removeCallbacks(hideBars);
                    v.post(hideBars);
                }
                return insets;
            });
        }
    }

    private final Runnable hideBars = this::hideSystemBars;

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    @SuppressWarnings("deprecation")
    private void hideSystemBars() {
        // SDL clears this when the game leaves fullscreen; left on, the system keeps room for the status bar
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
        if (Build.VERSION.SDK_INT < 30) {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
            return;
        }
        getWindow().setDecorFitsSystemWindows(false);
        WindowInsetsController c = getWindow().getInsetsController();
        if (c == null) return;
        c.hide(WindowInsets.Type.systemBars());
        c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    }

    private static final boolean ALL_FILES_ACCESS = Build.VERSION.SDK_INT >= 30;
    private static final int STORAGE_REQUEST = 0x4457;
    private static final int PICK_FOLDER_REQUEST = 0x4458;
    private static final int PICK_FILE_REQUEST = 0x4459;
    private boolean storageAsked;
    private boolean extracting;

    private boolean hasStorageAccess() {
        if (ALL_FILES_ACCESS) return Environment.isExternalStorageManager();
        return checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
                && checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    private File gameDirFile() {
        return new File(getFilesDir(), "game_dir.txt");
    }

    private File getSavedGameDir() {
        File f = gameDirFile();
        if (!f.exists()) return null;
        try (FileInputStream in = new FileInputStream(f)) {
            byte[] buf = new byte[(int) Math.min(f.length(), 4096)];
            int n = in.read(buf);
            if (n <= 0) return null;
            String path = new String(buf, 0, n, StandardCharsets.UTF_8).trim();
            return path.isEmpty() ? null : new File(path);
        } catch (Exception e) {
            return null;
        }
    }

    private void saveGameDir(File dir) {
        try (FileOutputStream out = new FileOutputStream(gameDirFile())) {
            out.write(dir.getAbsolutePath().getBytes(StandardCharsets.UTF_8));
        } catch (Exception ignored) {
        }
    }

    private void askForGame() {
        if (extracting || (dialog != null && dialog.isShowing())) return;
        File saved = getSavedGameDir();
        if (saved != null && hasGame(saved)) return;
        File own = getExternalFilesDir(null);
        if (own != null && hasGame(new File(own, "assets"))) return;
        if (!hasStorageAccess()) {
            if (!notNow) askAllFilesAccess();
            return;
        }
        File ext = Environment.getExternalStorageDirectory();
        File shared1 = new File(ext, SHARED);
        File shared2 = new File(ext, "Samurai Warriors");
        if (hasGame(shared1) || hasGame(new File(shared1, "assets")) || hasGame(shared2)) return;
        tellWhereTheGameGoes();
    }

    // default.xbe or a disc image in the folder, as native/game_files.cpp looks for them
    private static boolean hasGame(File dir) {
        if (dir == null || !dir.isDirectory()) return false;
        if (new File(dir, "default.xbe").exists()) return true;
        File[] files = dir.listFiles();
        if (files == null) return false;
        for (File f : files)
            if (f.isFile() && f.getName().toLowerCase().endsWith(".iso")) return true;
        return false;
    }

    private static File findFirstZip(File dir) {
        if (dir == null || !dir.isDirectory()) return null;
        File[] files = dir.listFiles();
        if (files == null) return null;
        for (File f : files)
            if (f.isFile() && f.getName().toLowerCase().endsWith(".zip")) return f;
        return null;
    }

    private void askAllFilesAccess() {
        dialog = new AlertDialog.Builder(this)
                .setTitle("Storage access")
                .setMessage("Samurai Warriors Android needs storage access so you can select your game folder or .iso / .zip file.\n\n"
                        + (ALL_FILES_ACCESS
                                ? "On the next screen turn on \"Allow access to manage all files\" for Samurai Warriors Android, then come back."
                                : "Allow Samurai Warriors Android to access your storage on the next screen."))
                .setCancelable(false)
                .setPositiveButton("Allow access", (d, w) -> openAccessSettings())
                .setNegativeButton("Not now", (d, w) -> notNow = true)
                .show();
    }

    private void tellWhereTheGameGoes() {
        dialog = new AlertDialog.Builder(this)
                .setTitle("Select Game Files")
                .setMessage("Choose the folder containing your Samurai Warriors Xbox .iso (or default.xbe), or select a .zip archive directly.\n\n"
                        + "• .iso files run directly (no extraction needed).\n"
                        + "• .zip archives are extracted once automatically and saved permanently.")
                .setCancelable(false)
                .setPositiveButton("Choose Folder", (d, w) -> pickGameFolder())
                .setNeutralButton("Choose .ZIP / .ISO", (d, w) -> pickGameFile())
                .show();
    }

    public void pickGameFolder() {
        if (!hasStorageAccess()) {
            askAllFilesAccess();
            return;
        }
        try {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION
                    | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
            startActivityForResult(intent, PICK_FOLDER_REQUEST);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "No folder picker available on this device.", Toast.LENGTH_LONG).show();
        }
    }

    private void pickGameFile() {
        if (!hasStorageAccess()) {
            askAllFilesAccess();
            return;
        }
        try {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivityForResult(intent, PICK_FILE_REQUEST);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "No file picker available on this device.", Toast.LENGTH_LONG).show();
        }
    }

    private static File resolveDocIdToFile(String docId) {
        if (docId == null) return null;
        int colon = docId.indexOf(':');
        if (colon < 0) return null;
        String vol = docId.substring(0, colon);
        String rel = docId.substring(colon + 1);
        if ("primary".equalsIgnoreCase(vol)) {
            return rel.isEmpty() ? Environment.getExternalStorageDirectory()
                    : new File(Environment.getExternalStorageDirectory(), rel);
        }
        return rel.isEmpty() ? new File("/storage/" + vol) : new File("/storage/" + vol + "/" + rel);
    }

    private String queryDisplayName(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst()) return c.getString(0);
        } catch (Exception ignored) {
        }
        String last = uri.getLastPathSegment();
        return last != null ? last : "game";
    }

    private long queryFileSize(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.SIZE}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getLong(0);
        } catch (Exception ignored) {
        }
        return -1;
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();

        if (requestCode == PICK_FOLDER_REQUEST) {
            String treeId = DocumentsContract.getTreeDocumentId(uri);
            File dir = resolveDocIdToFile(treeId);
            if (dir == null || !dir.isDirectory()) {
                Toast.makeText(this, "Could not access selected folder.", Toast.LENGTH_LONG).show();
                return;
            }
            if (hasGame(dir)) {
                saveGameDir(dir);
                Toast.makeText(this, "Game folder saved! Starting Samurai Warriors...", Toast.LENGTH_SHORT).show();
                return;
            }
            File zip = findFirstZip(dir);
            if (zip != null) {
                extractZipFromFile(zip, dir);
                return;
            }
            Toast.makeText(this, "No .iso, .zip, or default.xbe found in " + dir.getName(), Toast.LENGTH_LONG).show();
            tellWhereTheGameGoes();
        } else if (requestCode == PICK_FILE_REQUEST) {
            String name = queryDisplayName(uri);
            String lower = name.toLowerCase();
            File defaultDest = new File(Environment.getExternalStorageDirectory(), SHARED);
            defaultDest.mkdirs();

            if (lower.endsWith(".zip")) {
                extractZipFromUri(uri, name, queryFileSize(uri), defaultDest);
                return;
            }
            if (lower.endsWith(".iso")) {
                File direct = null;
                try {
                    if (DocumentsContract.isDocumentUri(this, uri)) {
                        direct = resolveDocIdToFile(DocumentsContract.getDocumentId(uri));
                    }
                } catch (Exception ignored) {
                }
                if (direct != null && direct.isFile() && direct.getParentFile() != null) {
                    saveGameDir(direct.getParentFile());
                    Toast.makeText(this, "ISO selected! Starting Samurai Warriors...", Toast.LENGTH_SHORT).show();
                    return;
                }
                copyIsoFromUri(uri, name, queryFileSize(uri), defaultDest);
                return;
            }
            Toast.makeText(this, "Please select a .iso or .zip file.", Toast.LENGTH_LONG).show();
            tellWhereTheGameGoes();
        }
    }

    @SuppressWarnings("deprecation")
    private void extractZipFromFile(File zipFile, File destDir) {
        extractZipTask(() -> new FileInputStream(zipFile), zipFile.getName(), zipFile.length(), destDir);
    }

    @SuppressWarnings("deprecation")
    private void extractZipFromUri(Uri uri, String name, long totalBytes, File destDir) {
        extractZipTask(() -> getContentResolver().openInputStream(uri), name, totalBytes, destDir);
    }

    private interface StreamSupplier {
        InputStream open() throws Exception;
    }

    @SuppressWarnings("deprecation")
    private void extractZipTask(StreamSupplier opener, String name, long totalBytes, File destDir) {
        extracting = true;
        ProgressDialog pd = new ProgressDialog(this);
        pd.setTitle("Extracting " + name);
        pd.setMessage("Extracting once... Next launch will start immediately.");
        pd.setProgressStyle(ProgressDialog.STYLE_HORIZONTAL);
        pd.setCancelable(false);
        pd.setIndeterminate(totalBytes <= 0);
        pd.setMax(100);
        pd.show();

        new Thread(() -> {
            try (InputStream raw = opener.open();
                 BufferedInputStream bis = new BufferedInputStream(raw, 256 * 1024);
                 ZipInputStream zis = new ZipInputStream(bis)) {
                destDir.mkdirs();
                String destCanonical = destDir.getCanonicalPath() + File.separator;
                byte[] buf = new byte[256 * 1024];
                long written = 0;
                long lastUi = 0;
                ZipEntry entry;
                while ((entry = zis.getNextEntry()) != null) {
                    File out = new File(destDir, entry.getName());
                    if (!out.getCanonicalPath().startsWith(destCanonical)) {
                        zis.closeEntry();
                        continue;
                    }
                    if (entry.isDirectory()) {
                        out.mkdirs();
                    } else {
                        File parent = out.getParentFile();
                        if (parent != null) parent.mkdirs();
                        try (BufferedOutputStream bos = new BufferedOutputStream(new FileOutputStream(out), 256 * 1024)) {
                            int n;
                            while ((n = zis.read(buf)) > 0) {
                                bos.write(buf, 0, n);
                                written += n;
                                long now = System.currentTimeMillis();
                                if (now - lastUi > 200) {
                                    lastUi = now;
                                    final long mb = written / (1024 * 1024);
                                    final int pct = totalBytes > 0 ? (int) Math.min(99, (written * 100L) / Math.max(totalBytes, 1L)) : 0;
                                    runOnUiThread(() -> {
                                        if (totalBytes > 0) pd.setProgress(pct);
                                        pd.setMessage("Extracted " + mb + " MB... (one-time setup)");
                                    });
                                }
                            }
                        }
                    }
                    zis.closeEntry();
                }
                // Check if files were nested inside a single top-level subfolder
                File finalDir = destDir;
                if (!hasGame(finalDir)) {
                    File[] subs = destDir.listFiles();
                    if (subs != null) {
                        for (File s : subs) {
                            if (s.isDirectory() && hasGame(s)) {
                                finalDir = s;
                                break;
                            }
                        }
                    }
                }
                final File chosen = finalDir;
                saveGameDir(chosen);
                runOnUiThread(() -> {
                    pd.dismiss();
                    extracting = false;
                    if (hasGame(chosen)) {
                        Toast.makeText(this, "Extraction complete! Starting Samurai Warriors...", Toast.LENGTH_SHORT).show();
                    } else {
                        Toast.makeText(this, "Extracted, but no .iso or default.xbe found.", Toast.LENGTH_LONG).show();
                        tellWhereTheGameGoes();
                    }
                });
            } catch (Exception e) {
                runOnUiThread(() -> {
                    pd.dismiss();
                    extracting = false;
                    Toast.makeText(this, "Extract failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
                    tellWhereTheGameGoes();
                });
            }
        }).start();
    }

    @SuppressWarnings("deprecation")
    private void copyIsoFromUri(Uri uri, String name, long totalBytes, File destDir) {
        extracting = true;
        ProgressDialog pd = new ProgressDialog(this);
        pd.setTitle("Importing " + name);
        pd.setMessage("Copying once... Next launch will start immediately.");
        pd.setProgressStyle(ProgressDialog.STYLE_HORIZONTAL);
        pd.setCancelable(false);
        pd.setIndeterminate(totalBytes <= 0);
        pd.setMax(100);
        pd.show();

        new Thread(() -> {
            File out = new File(destDir, name);
            try (InputStream in = getContentResolver().openInputStream(uri);
                 BufferedOutputStream bos = new BufferedOutputStream(new FileOutputStream(out), 256 * 1024)) {
                byte[] buf = new byte[256 * 1024];
                long written = 0;
                long lastUi = 0;
                int n;
                while ((n = in.read(buf)) > 0) {
                    bos.write(buf, 0, n);
                    written += n;
                    long now = System.currentTimeMillis();
                    if (now - lastUi > 200) {
                        lastUi = now;
                        final long mb = written / (1024 * 1024);
                        final int pct = totalBytes > 0 ? (int) Math.min(99, (written * 100L) / Math.max(totalBytes, 1L)) : 0;
                        runOnUiThread(() -> {
                            if (totalBytes > 0) pd.setProgress(pct);
                            pd.setMessage("Imported " + mb + " MB... (one-time setup)");
                        });
                    }
                }
                saveGameDir(destDir);
                runOnUiThread(() -> {
                    pd.dismiss();
                    extracting = false;
                    Toast.makeText(this, "Import complete! Starting Samurai Warriors...", Toast.LENGTH_SHORT).show();
                });
            } catch (Exception e) {
                runOnUiThread(() -> {
                    pd.dismiss();
                    extracting = false;
                    Toast.makeText(this, "Import failed: " + e.getMessage(), Toast.LENGTH_LONG).show();
                    tellWhereTheGameGoes();
                });
            }
        }).start();
    }

    private void openAccessSettings() {
        if (!ALL_FILES_ACCESS) {
            boolean ask = !storageAsked || shouldShowRequestPermissionRationale(Manifest.permission.READ_EXTERNAL_STORAGE);
            if (ask) {
                storageAsked = true;
                requestPermissions(new String[] {Manifest.permission.READ_EXTERNAL_STORAGE,
                        Manifest.permission.WRITE_EXTERNAL_STORAGE}, STORAGE_REQUEST);
            } else {
                startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                        Uri.parse("package:" + getPackageName())));
            }
            return;
        }
        try {
            startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())));
        } catch (ActivityNotFoundException e) {
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            } catch (ActivityNotFoundException e2) {
                startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                        Uri.parse("package:" + getPackageName())));
            }
        }
    }
}
