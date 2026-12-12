// Teste l'actualisation d'une texture RGBA sans remplacer sa ressource SDL.
#include "scene/resources/texture.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

int main() {
	if (SDL_Init(0) != 0) {
		std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		return 1;
	}

	SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, 2, 2, 32, SDL_PIXELFORMAT_RGBA32);
	if (!surface) {
		std::fprintf(stderr, "SDL_CreateRGBSurfaceWithFormat: %s\n", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
	if (!renderer) {
		std::fprintf(stderr, "SDL_CreateSoftwareRenderer: %s\n", SDL_GetError());
		SDL_FreeSurface(surface);
		SDL_Quit();
		return 1;
	}

	int failures = 0;
	auto check = [&](bool condition, const char *name) {
		if (condition) {
			std::printf("OK     %s\n", name);
		} else {
			std::printf("ECHEC  %s\n", name);
			failures++;
		}
	};

	RenderingServer rendering_server;
	rendering_server.init(renderer);
	const std::array<uint8_t, 16> first_pixels = {
		255, 0, 0, 255, 255, 0, 0, 255,
		255, 0, 0, 255, 255, 0, 0, 255,
	};
	const std::array<uint8_t, 16> updated_pixels = {
		0, 64, 255, 255, 0, 64, 255, 255,
		0, 64, 255, 255, 0, 64, 255, 255,
	};
	Ref<Texture2D> texture = Texture2D::create_from_rgba(
		2, 2, first_pixels.data(), RenderingServer::TEXTURE_FILTER_NEAREST);
	check(texture.is_valid() && texture->get_rid().is_valid(), "création d'une texture RGBA");

	if (texture.is_valid() && texture->get_rid().is_valid()) {
		const RID original = texture->get_rid();
		texture->set_rgba(2, 2, updated_pixels.data(), RenderingServer::TEXTURE_FILTER_LINEAR);
		check(texture->get_rid() == original, "mise à jour de même taille : RID SDL conservé");
		check(texture->get_pixels().size() == updated_pixels.size() &&
				std::equal(texture->get_pixels().begin(), texture->get_pixels().end(), updated_pixels.begin()),
				"la copie RGBA CPU reflète les nouveaux pixels");

		SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
		SDL_RenderClear(renderer);
		SDL_Texture *native = rendering_server.texture_get_native(texture->get_rid());
		SDL_Rect destination = { 0, 0, 2, 2 };
		const int copy_result = native ? SDL_RenderCopy(renderer, native, nullptr, &destination) : -1;
		std::array<uint8_t, 16> rendered_pixels = {};
		const int read_result = SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_RGBA32,
			rendered_pixels.data(), 2 * 4);
		check(copy_result == 0 && read_result == 0 && rendered_pixels[0] == 0 &&
			rendered_pixels[1] == 64 && rendered_pixels[2] == 255 && rendered_pixels[3] == 255,
			"le renderer SDL affiche les nouveaux pixels");

		const std::array<uint8_t, 32> larger_pixels = {};
		texture->set_rgba(4, 2, larger_pixels.data(), RenderingServer::TEXTURE_FILTER_NEAREST);
		check(texture->get_rid().is_valid() && texture->get_rid() != original &&
				texture->get_width() == 4 && texture->get_height() == 2,
				"changement de dimensions : texture recréée proprement");
	}

	texture.unref();
	rendering_server.finish();
	SDL_DestroyRenderer(renderer);
	SDL_FreeSurface(surface);
	SDL_Quit();

	std::printf("BILAN TEXTURE : %d vérification(s) échouée(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
