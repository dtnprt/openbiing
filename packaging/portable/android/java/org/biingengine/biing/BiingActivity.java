package org.biingengine.biing;

import android.os.Bundle;
import java.io.File;
import org.libsdl.app.SDLActivity;

public class BiingActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle state) {
        // make the place for the player's game files, so that it can be found over USB
        File game = getExternalFilesDir("game");
        if (game != null) game.mkdirs();
        super.onCreate(state);
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"SDL3", "main"};
    }
}
