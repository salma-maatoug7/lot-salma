#include "header.h"

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;

    Game g;

    if (!game_init(&g)) {
        fprintf(stderr, "Failed to initialize game.\n");
        return EXIT_FAILURE;
    }

    /* ── Game loop — capped at 60 FPS ─────────────────────── */
    const Uint32 FRAME_MS = 1000 / 60;

    while (g.running) {
        Uint32 t0 = SDL_GetTicks();

        update_game(&g);
        render_frame(&g);

        Uint32 elapsed = SDL_GetTicks() - t0;
        if (elapsed < FRAME_MS)
            SDL_Delay(FRAME_MS - elapsed);
    }

    game_quit(&g);
    return EXIT_SUCCESS;
}
