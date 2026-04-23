#ifndef HEADER_H
#define HEADER_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define WINDOW_W   960
#define WINDOW_H   540
#define TITLE      "NightFight"

#define GROUND_Y   460
#define GRAVITY    1
#define JUMP_FORCE (-15)
#define SPEED      4

/* Taille affichée à l'écran — plus petite */
#define HERO_W     48
#define HERO_H     65
#define ENEMY_W    60
#define ENEMY_H    70

/* Sheet ennemi : 6 cols x 4 rows, 64x64 par cellule */
#define CELL_W     64
#define CELL_H     64
#define ROW_IDLE   0
#define ROW_WALK   1
#define ROW_ATTACK 2
#define ROW_DEATH  3
#define FRAMES_IDLE   1
#define FRAMES_WALK   6
#define FRAMES_ATTACK 4
#define FRAMES_DEATH  4
#define ANIM_SPEED    6

#define MAX_HP         100
#define ATTACK_DAMAGE   10
#define ATTACK_RANGE    65
#define ATTACK_FRAMES   20
#define HIT_COOLDOWN    35

#define MAX_COINS  10
#define COIN_R      9
#define COIN_VALUE  5

#define MAX_PLAT   8

typedef enum { STATE_ALIVE=0, STATE_HURT, STATE_DEAD } CharState;
typedef struct { SDL_Rect rect; } Platform;

typedef struct {
    float x, y, vx, vy;
    int   w, h;
    int   hp, max_hp;
    CharState state;
    int   facing;
    int   on_ground;
    int   jumps;        /* double jump: 0=sol, 1=premier saut, 2=utilisé */
    int   attacking, attack_timer;
    int   hit_cooldown, death_locked;
    /* ennemi anim */
    int   anim_row, anim_frame, anim_timer;
    /* héros : PNG individuels */
    SDL_Texture *t_stand, *t_run, *t_attack, *t_dead1, *t_dead2;
    /* ennemi : sheet */
    SDL_Texture *t_sheet;
} Character;

typedef struct {
    float x, y, bob;
    int   active;
} Coin;

typedef struct {
    SDL_Window   *window;
    SDL_Renderer *renderer;
    SDL_Texture  *t_heart;
    Character     p1, p2;
    Platform      plat[MAX_PLAT];
    int           nplat;
    Coin          coins[MAX_COINS];
    int           score1, score2;
    int           running, frame_count, game_over;
} Game;

int          game_init    (Game *g);
void         game_quit    (Game *g);
void         game_reset   (Game *g);
SDL_Texture *load_tex     (SDL_Renderer *r, const char *name);
int          bbox         (SDL_Rect a, SDL_Rect b);
SDL_Rect     hitbox       (const Character *c);
SDL_Rect     atkbox       (const Character *c);
void         handle_input (Game *g);
void         update_char  (Character *c, Game *g);
void         check_combat (Game *g);
void         check_coins  (Game *g);
void         update_game  (Game *g);
void         render_frame (Game *g);

#endif
