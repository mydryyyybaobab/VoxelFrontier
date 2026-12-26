package game.voxelfrontier.nativepreview;

import org.libsdl.app.SDLActivity;
import android.os.Bundle;
import android.widget.Toast;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Locale;

// Android owns native loading, Java lifecycle, gestures and OS transport.
// Gameplay stays in the shared C++20/C core; there is no duplicate Java world.
public final class FrontierActivity extends SDLActivity {
    private static final int CORE_ABI = 1;
    private volatile boolean closing;
    private static native int nativeCoreAbiVersion();
    private static native boolean nativeNavigateBack();

    @Override protected String[] getLibraries() {
        return new String[] {"SDL2", "main"};
    }

    @Override public void loadLibraries() {
        super.loadLibraries();
        if (nativeCoreAbiVersion() != CORE_ABI) {
            throw new UnsatisfiedLinkError("Voxel Frontier shared core ABI mismatch");
        }
    }

    // Only the installed package's own native entry point is used. Do not
    // convert exported Android Intent data to C/C++ command-line flags.
    @Override protected String getMainFunction() { return "SDL_main"; }
    @Override protected String[] getArguments() { return new String[0]; }

    @Override protected void onCreate(Bundle state) {
        closing = false;
        super.onCreate(state);
    }

    @Override protected void onDestroy() {
        closing = true;
        // SDL owns quitting/pausing the actual game thread. The core retains
        // its original save-on-quit and save-on-background semantics.
        super.onDestroy();
    }

    @Override public void onBackPressed() {
        // System navigation gesture: let the same native Escape/menu route
        // used by other platforms handle saving, inventory, and pause menus.
        // SDL itself continues to handle physical keyboard events and IME.
        if (!mBrokenLibraries && mSDLThread != null && !closing) {
            if (!nativeNavigateBack()) {
                Toast.makeText(this, "Подожди завершения загрузки", Toast.LENGTH_SHORT).show();
            }
            return;
        }
        super.onBackPressed();
    }

    public byte[] frontierRequest(String url, String body, String token, int timeout) {
        if (closing || timeout <= 0 || timeout > 5000) return null;
        HttpURLConnection connection = null;
        try {
            URL u = new URL(url);
            if (!"https".equals(u.getProtocol())
                    || !"voxel-frontier-relay.onrender.com".equals(u.getHost())
                    || u.getUserInfo() != null || u.getPort() != -1 || u.getRef() != null
                    || !u.getPath().startsWith("/api/")) return null;
            connection = (HttpURLConnection)u.openConnection();
            connection.setInstanceFollowRedirects(false);
            connection.setConnectTimeout(timeout);
            connection.setReadTimeout(timeout);
            connection.setUseCaches(false);
            if (token != null) connection.setRequestProperty("Authorization", "Bearer " + token);
            if (body != null) {
                byte[] bytes = body.getBytes(StandardCharsets.UTF_8);
                connection.setRequestMethod("POST");
                connection.setDoOutput(true);
                connection.setFixedLengthStreamingMode(bytes.length);
                connection.setRequestProperty("Content-Type", "application/json");
                try (OutputStream output = connection.getOutputStream()) { output.write(bytes); }
            }
            int status = connection.getResponseCode();
            if (status < 100 || status > 599) return null;
            ByteArrayOutputStream result = new ByteArrayOutputStream();
            int replyLimit = "/api/input".equals(u.getPath()) ? 8192 :
                    "/api/chunk".equals(u.getPath()) ? 65536 : 1048576;
            result.write(String.format(Locale.ROOT, "%03d", status).getBytes(StandardCharsets.US_ASCII));
            try (InputStream in = status >= 400 ? connection.getErrorStream() : connection.getInputStream()) {
                if (in != null) {
                    byte[] buffer = new byte[4096];
                    for (int n; (n = in.read(buffer)) != -1;) {
                        if (closing || n >= replyLimit - result.size()) return null;
                        result.write(buffer, 0, n);
                    }
                }
            }
            return result.toByteArray();
        } catch (Exception ignored) {
            return null;
        } finally {
            if (connection != null) connection.disconnect();
        }
    }
}
