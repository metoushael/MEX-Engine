// Activité d'un jeu MEX sous Android : celle de SDL, qui charge libSDL2.so puis libmain.so
// (le moteur MEX) et appelle SDL_main dans un fil d'exécution à part.
package org.metoushela.mex;

import org.libsdl.app.SDLActivity;

public class MexActivity extends SDLActivity {
	@Override
	protected String[] getLibraries() {
		return new String[] { "SDL2", "main" };
	}
}
