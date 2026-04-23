#include "header.h"
#include <unistd.h>
#include <libgen.h>

/* ── chemin assets ──────────────────────────────────── */
static char ADIR[512] = "assets/";
static void init_dir(void) {
    char buf[512]={0};
    if (readlink("/proc/self/exe",buf,511)>0) {
        char tmp[512]; memcpy(tmp,buf,512);
        snprintf(ADIR,512,"%s/assets/",dirname(tmp));
    }
    fprintf(stderr,"assets: %s\n",ADIR);
}
SDL_Texture *load_tex(SDL_Renderer *r, const char *name) {
    char p[512]; snprintf(p,512,"%s%s",ADIR,name);
    SDL_Texture *t = IMG_LoadTexture(r,p);
    if (!t) fprintf(stderr,"MISS: %s\n",p);
    else { SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
           fprintf(stderr,"OK: %s\n",p); }
    return t;
}

/* ── fallback ennemi ─────────────────────────────────
   Sheet 64×64 par cellule, 6 cols × 4 rows           */
static SDL_Texture *make_enemy_sheet(SDL_Renderer *r) {
    SDL_Texture *t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_TARGET,CELL_W*6,CELL_H*4);
    SDL_SetRenderTarget(r,t);
    SDL_SetRenderDrawColor(r,0,0,0,0); SDL_RenderClear(r);
    int mf[]={FRAMES_IDLE,FRAMES_WALK,FRAMES_ATTACK,FRAMES_DEATH};
    for(int row=0;row<4;row++) for(int col=0;col<mf[row];col++){
        int cx=col*CELL_W+CELL_W/2, cy=(row+1)*CELL_H-6;
        /* corps */
        Uint8 rr=180,gg=30,bb=30;
        if(row==ROW_ATTACK){rr=255;gg=20;bb=20;}
        if(row==ROW_DEATH) {rr=100;gg=20;bb=20;}
        SDL_SetRenderDrawColor(r,rr,gg,bb,255);
        SDL_Rect body={cx-10,cy-38,20,28}; SDL_RenderFillRect(r,&body);
        /* tête */
        SDL_Rect head={cx-9,cy-52,18,16};  SDL_RenderFillRect(r,&head);
        /* jambes */
        int lo=(row==ROW_WALK)?(col%2*8-4):0;
        SDL_Rect l1={cx-9,cy-10,8,12};  SDL_RenderFillRect(r,&l1);
        SDL_Rect l2={cx+1,cy-10+lo,8,12}; SDL_RenderFillRect(r,&l2);
        /* bras attaque */
        if(row==ROW_ATTACK&&col>=1){
            SDL_Rect arm={cx+10,cy-32,10+col*5,6}; SDL_RenderFillRect(r,&arm);}
        /* mort couché */
        if(row==ROW_DEATH&&col>=2){
            SDL_Rect fl={cx-18+col*3,cy-8,36,10}; SDL_RenderFillRect(r,&fl);}
        /* yeux */
        SDL_SetRenderDrawColor(r,255,80,80,255);
        SDL_Rect e1={cx-6,cy-48,5,5},e2={cx+1,cy-48,5,5};
        SDL_RenderFillRect(r,&e1); SDL_RenderFillRect(r,&e2);
    }
    SDL_SetRenderTarget(r,NULL);
    SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
    return t;
}
/* fallback héros : rectangle coloré avec visage */
static SDL_Texture *make_hero_tex(SDL_Renderer *r,Uint8 R,Uint8 G,Uint8 B) {
    SDL_Texture *t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_TARGET,HERO_W,HERO_H);
    SDL_SetRenderTarget(r,t);
    SDL_SetRenderDrawColor(r,R,G,B,255); SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r,255,255,255,255);
    SDL_Rect e1={HERO_W/2-12,HERO_H/4,8,8},e2={HERO_W/2+4,HERO_H/4,8,8};
    SDL_RenderFillRect(r,&e1); SDL_RenderFillRect(r,&e2);
    SDL_SetRenderTarget(r,NULL);
    SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
    return t;
}
static SDL_Texture *make_heart(SDL_Renderer *r) {
    SDL_Texture *t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_TARGET,18,18);
    SDL_SetRenderTarget(r,t);
    SDL_SetRenderDrawColor(r,0,0,0,0); SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r,220,40,60,255);
    int h[][2]={{3,5},{4,3},{5,2},{7,2},{9,3},{11,2},{13,2},{14,3},{15,5},
                {15,7},{9,13},{3,7}};
    for(int i=0;i<11;i++)
        SDL_RenderDrawLine(r,h[i][0],h[i][1],h[i+1][0],h[i+1][1]);
    SDL_SetRenderTarget(r,NULL);
    SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
    return t;
}

/* ── init personnages ────────────────────────────────── */
static void coins_spawn(Game *g);

static void hero_init(Character *c,float x,int facing,
    SDL_Texture *ts,SDL_Texture *tr,SDL_Texture *ta,
    SDL_Texture *td1,SDL_Texture *td2) {
    memset(c,0,sizeof(*c));
    c->x=x; c->y=(float)(GROUND_Y-HERO_H);
    c->w=HERO_W; c->h=HERO_H;
    c->hp=c->max_hp=MAX_HP;
    c->state=STATE_ALIVE; c->facing=facing;
    c->t_stand=ts; c->t_run=tr; c->t_attack=ta;
    c->t_dead1=td1; c->t_dead2=td2;
}
static void enemy_init(Character *c,float x,int facing,SDL_Texture *sheet){
    memset(c,0,sizeof(*c));
    c->x=x; c->y=(float)(GROUND_Y-ENEMY_H);
    c->w=ENEMY_W; c->h=ENEMY_H;
    c->hp=c->max_hp=MAX_HP;
    c->state=STATE_ALIVE; c->facing=facing;
    c->t_sheet=sheet;
}
static void aset(Character *c,int row){
    if(c->death_locked||c->anim_row==row)return;
    c->anim_row=row; c->anim_frame=0; c->anim_timer=0;
}
static int mf(int row){
    if(row==ROW_WALK)  return FRAMES_WALK;
    if(row==ROW_ATTACK)return FRAMES_ATTACK;
    if(row==ROW_DEATH) return FRAMES_DEATH;
    return FRAMES_IDLE;
}

/* ════════════════════════════════════════════════════
   GAME INIT
   ════════════════════════════════════════════════════ */
int game_init(Game *g){
    memset(g,0,sizeof(*g));
    init_dir();
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)<0){fprintf(stderr,"SDL:%s\n",SDL_GetError());return 0;}
    if(!(IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG))fprintf(stderr,"IMG:%s\n",IMG_GetError());
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);
    char mpath[512]; snprintf(mpath,512,"%smusic.mp3",ADIR);
    Mix_Music *music = Mix_LoadMUS(mpath);
    if(music) Mix_PlayMusic(music, -1);
    g->window=SDL_CreateWindow(TITLE,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        WINDOW_W,WINDOW_H,0);
    if(!g->window)return 0;
    g->renderer=SDL_CreateRenderer(g->window,-1,
        SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!g->renderer)return 0;
    SDL_SetRenderDrawBlendMode(g->renderer,SDL_BLENDMODE_BLEND);

    /* héros PNG */
    SDL_Texture *ts=load_tex(g->renderer,"standing.png");
    SDL_Texture *tr=load_tex(g->renderer,"running.png");
    SDL_Texture *ta=load_tex(g->renderer,"attack.png");
    SDL_Texture *td1=load_tex(g->renderer,"dead1.png");
    SDL_Texture *td2=load_tex(g->renderer,"dead2.png");
    if(!ts) ts =make_hero_tex(g->renderer,70,130,255);
    if(!tr) tr =make_hero_tex(g->renderer,60,110,230);
    if(!ta) ta =make_hero_tex(g->renderer,40, 80,200);
    if(!td1)td1=make_hero_tex(g->renderer,50, 50,150);
    if(!td2)td2=make_hero_tex(g->renderer,30, 30,100);

    /* ennemi */
    SDL_Texture *es=load_tex(g->renderer,"enemy.png");
    if(!es)es=make_enemy_sheet(g->renderer);

    /* cœur */
    g->t_heart=load_tex(g->renderer,"heart.png");
    if(!g->t_heart)g->t_heart=make_heart(g->renderer);

    hero_init (&g->p1, 80.f,+1,ts,tr,ta,td1,td2);
    enemy_init(&g->p2,860.f,-1,es);

    /* plateformes */
#define PL(X,Y,W,H) g->plat[g->nplat++]=(Platform){{X,Y,W,H}}
    PL(0,      GROUND_Y,WINDOW_W,WINDOW_H-GROUND_Y);
    PL(160,    350,160,14);
    PL(390,    300,180,14);
    PL(730,    370,150,14);
    PL(240,    GROUND_Y-40,40,40);
    PL(560,    GROUND_Y-44,44,44);
    PL(690,    GROUND_Y-34,34,34);
#undef PL

    coins_spawn(g);
    g->running=1;
    return 1;
}

static void coins_spawn(Game *g){
    float pos[][2]={
        {150,GROUND_Y-25},{320,GROUND_Y-25},{480,GROUND_Y-25},
        {650,GROUND_Y-25},{820,GROUND_Y-25},
        {130,340},{180,340},
        {430,292},{470,292},
        {780,362}
    };
    for(int i=0;i<MAX_COINS;i++){
        g->coins[i].x=pos[i][0]; g->coins[i].y=pos[i][1];
        g->coins[i].active=1;    g->coins[i].bob=(float)(i*25);
    }
}

void game_quit(Game *g){
    if(g->p1.t_stand) SDL_DestroyTexture(g->p1.t_stand);
    if(g->p1.t_run)   SDL_DestroyTexture(g->p1.t_run);
    if(g->p1.t_attack)SDL_DestroyTexture(g->p1.t_attack);
    if(g->p1.t_dead1) SDL_DestroyTexture(g->p1.t_dead1);
    if(g->p1.t_dead2) SDL_DestroyTexture(g->p1.t_dead2);
    if(g->p2.t_sheet) SDL_DestroyTexture(g->p2.t_sheet);
    if(g->t_heart)    SDL_DestroyTexture(g->t_heart);
    if(g->renderer)   SDL_DestroyRenderer(g->renderer);
    if(g->window)     SDL_DestroyWindow(g->window);
    Mix_HaltMusic(); Mix_CloseAudio(); IMG_Quit(); SDL_Quit();
}

void game_reset(Game *g){
    SDL_Texture *ts=g->p1.t_stand,*tr=g->p1.t_run,*ta=g->p1.t_attack,
                *td1=g->p1.t_dead1,*td2=g->p1.t_dead2,*es=g->p2.t_sheet;
    hero_init (&g->p1, 80.f,+1,ts,tr,ta,td1,td2);
    enemy_init(&g->p2,860.f,-1,es);
    g->score1=g->score2=0; g->game_over=0; g->frame_count=0;
    coins_spawn(g);
}

/* ════════════════════════════════════════════════════
   COLLISION
   ════════════════════════════════════════════════════ */
int bbox(SDL_Rect a,SDL_Rect b){
    return a.x<b.x+b.w && a.x+a.w>b.x && a.y<b.y+b.h && a.y+a.h>b.y;
}
SDL_Rect hitbox(const Character *c){
    return (SDL_Rect){(int)c->x+6,(int)c->y+4,c->w-12,c->h-4};
}
SDL_Rect atkbox(const Character *c){
    if(!c->attacking)return(SDL_Rect){0,0,0,0};
    SDL_Rect h=hitbox(c);
    if(c->facing>0)return(SDL_Rect){h.x+h.w,h.y+h.h/4,ATTACK_RANGE,h.h/2};
    else           return(SDL_Rect){h.x-ATTACK_RANGE,h.y+h.h/4,ATTACK_RANGE,h.h/2};
}

/* ════════════════════════════════════════════════════
   INPUT
   ════════════════════════════════════════════════════ */
void handle_input(Game *g){
    SDL_Event e;
    while(SDL_PollEvent(&e)){
        if(e.type==SDL_QUIT||(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE))
            {g->running=0;return;}
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_r) game_reset(g);
        /* double jump P1: Z */
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_z
           &&g->p1.state!=STATE_DEAD&&!g->p1.death_locked&&g->p1.jumps<2){
            g->p1.vy=JUMP_FORCE; g->p1.jumps++; g->p1.on_ground=0;}
        /* double jump P2: fleche haut */
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_UP
           &&g->p2.state!=STATE_DEAD&&!g->p2.death_locked&&g->p2.jumps<2){
            g->p2.vy=JUMP_FORCE; g->p2.jumps++; g->p2.on_ground=0;}
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_SPACE
           &&g->p1.state!=STATE_DEAD&&!g->p1.attacking&&!g->p1.death_locked)
            {g->p1.attacking=1;g->p1.attack_timer=ATTACK_FRAMES;}
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_RETURN
           &&g->p2.state!=STATE_DEAD&&!g->p2.attacking&&!g->p2.death_locked)
            {g->p2.attacking=1;g->p2.attack_timer=ATTACK_FRAMES;aset(&g->p2,ROW_ATTACK);}
    }
    const Uint8 *k=SDL_GetKeyboardState(NULL);
    /* P1 */
    if(g->p1.state!=STATE_DEAD&&!g->p1.death_locked&&!g->p1.attacking){
        /* vx: on remet à 0 seulement si aucune touche directionnelle */
        if(!k[SDL_SCANCODE_Q]&&!k[SDL_SCANCODE_D]) g->p1.vx=0;
        if(k[SDL_SCANCODE_Q]){g->p1.vx=-SPEED;g->p1.facing=-1;}
        if(k[SDL_SCANCODE_D]){g->p1.vx= SPEED;g->p1.facing=+1;}
        /* Z saute — fonctionne même si on se déplace */
        /* saut géré dans SDL_KEYDOWN pour le double jump */
    }
    /* P2 */
    if(g->p2.state!=STATE_DEAD&&!g->p2.death_locked&&!g->p2.attacking){
        g->p2.vx=0;
        if(k[SDL_SCANCODE_LEFT]) {g->p2.vx=-SPEED;g->p2.facing=-1;}
        if(k[SDL_SCANCODE_RIGHT]){g->p2.vx= SPEED;g->p2.facing=+1;}
        
        if(g->p2.state!=STATE_HURT&&!g->p2.attacking)
            aset(&g->p2,(g->p2.vx!=0)?ROW_WALK:ROW_IDLE);
    }
}

/* ════════════════════════════════════════════════════
   UPDATE PERSONNAGE  — ANTI-VIBRATION
   On pose le perso exactement sur la surface, vy=0
   ════════════════════════════════════════════════════ */
void update_char(Character *c,Game *g){
    /* anim ennemi */
    if(c->t_sheet){
        if(++c->anim_timer>=ANIM_SPEED){
            c->anim_timer=0;
            int n=mf(c->anim_row);
            if(c->anim_row==ROW_DEATH){
                if(c->anim_frame<n-1)c->anim_frame++;
                else c->death_locked=1;
            } else c->anim_frame=(c->anim_frame+1)%n;
        }
    }
    /* timers */
    if(c->attack_timer>0&&--c->attack_timer==0){
        c->attacking=0;
        if(c->t_sheet&&!c->death_locked&&c->state!=STATE_HURT)aset(c,ROW_IDLE);
    }
    if(c->hit_cooldown>0&&--c->hit_cooldown==0&&c->state==STATE_HURT){
        c->state=STATE_ALIVE;
        if(c->t_sheet&&!c->attacking&&!c->death_locked)aset(c,ROW_IDLE);
    }
    if(c->state==STATE_DEAD)return;

    /* physique */
    c->vy+=GRAVITY;
    c->x+=c->vx;
    c->y+=c->vy;
    c->on_ground=0;

    /* collision plateformes — résolution MTV propre */
    for(int i=0;i<g->nplat;i++){
        SDL_Rect pr=g->plat[i].rect;
        SDL_Rect cr={(int)c->x,(int)c->y,c->w,c->h};
        if(!bbox(cr,pr))continue;

        int pd=(cr.y+cr.h)-pr.y;   /* pénétration bas  */
        int pu=pr.y+pr.h-cr.y;     /* pénétration haut */
        int pl=pr.x+pr.w-cr.x;     /* pénétration gauche */
        int pr2=(cr.x+cr.w)-pr.x;  /* pénétration droite */

        /* axe de moindre pénétration */
        int mn=pd;
        if(pu <mn)mn=pu;
        if(pl <mn)mn=pl;
        if(pr2<mn)mn=pr2;

        if(mn==pd&&c->vy>=0){
            /* atterrissage : position EXACTE, pas d'offset */
            c->y=(float)(pr.y-c->h);
            c->vy=0; c->on_ground=1; c->jumps=0;
        } else if(mn==pu&&c->vy<0){
            c->y=(float)(pr.y+pr.h);
            c->vy=0;
        } else if(mn==pr2&&c->vx>=0){
            c->x=(float)(pr.x-c->w);
            c->vx=0;
        } else if(mn==pl&&c->vx<=0){
            c->x=(float)(pr.x+pr.w);
            c->vx=0;
        }
    }

    /* bords */
    if(c->x<0){c->x=0;c->vx=0;}
    if(c->x>WINDOW_W-c->w){c->x=(float)(WINDOW_W-c->w);c->vx=0;}
    if(c->y>WINDOW_H){c->y=(float)(GROUND_Y-c->h);c->vy=0;
        if((c->hp-=10)<=0){c->hp=0;c->state=STATE_DEAD;}}
}

/* ════════════════════════════════════════════════════
   COMBAT + PIÈCES
   ════════════════════════════════════════════════════ */
void check_combat(Game *g){
    if(g->p1.attacking&&g->p2.hit_cooldown==0&&g->p2.state!=STATE_DEAD)
        if(bbox(atkbox(&g->p1),hitbox(&g->p2))){
            g->p2.hp-=ATTACK_DAMAGE; g->p2.hit_cooldown=HIT_COOLDOWN;
            if(g->p2.hp<=0){g->p2.hp=0;g->p2.state=STATE_DEAD;g->p2.vx=0;
                aset(&g->p2,ROW_DEATH);g->p2.death_locked=0;}
            else g->p2.state=STATE_HURT;
        }
    if(g->p2.attacking&&g->p1.hit_cooldown==0&&g->p1.state!=STATE_DEAD)
        if(bbox(atkbox(&g->p2),hitbox(&g->p1))){
            g->p1.hp-=ATTACK_DAMAGE; g->p1.hit_cooldown=HIT_COOLDOWN;
            if(g->p1.hp<=0){g->p1.hp=0;g->p1.state=STATE_DEAD;g->p1.vx=0;
                g->p1.death_locked=0;}
            else g->p1.state=STATE_HURT;
        }
    if(!g->game_over){
        if(g->p1.state==STATE_DEAD)g->game_over=2;
        if(g->p2.state==STATE_DEAD&&g->p2.death_locked)g->game_over=1;
    }
}
void check_coins(Game *g){
    for(int i=0;i<MAX_COINS;i++){
        if(!g->coins[i].active)continue;
        g->coins[i].bob+=0.07f;
        SDL_Rect cr={(int)g->coins[i].x-COIN_R,
                     (int)g->coins[i].y-COIN_R-(int)(sinf(g->coins[i].bob)*3),
                     COIN_R*2,COIN_R*2};
        if(g->p1.state!=STATE_DEAD&&bbox(hitbox(&g->p1),cr))
            {g->coins[i].active=0;g->score1+=COIN_VALUE;}
        if(g->p2.state!=STATE_DEAD&&bbox(hitbox(&g->p2),cr))
            {g->coins[i].active=0;g->score2+=COIN_VALUE;}
    }
}
void update_game(Game *g){
    if(!g->running)return;
    handle_input(g);
    update_char(&g->p1,g);
    update_char(&g->p2,g);
    check_combat(g);
    check_coins(g);
    g->frame_count++;
}

/* ════════════════════════════════════════════════════
   RENDU
   ════════════════════════════════════════════════════ */
/* police pixel 5×7 */
static const Uint8 F5[36][7]={
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30, 9, 9, 9, 9, 9,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14, 4, 4, 4, 4, 4,14},
    { 7, 2, 2, 2, 2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,17,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14, 1, 1,30},{31, 4, 4, 4, 4, 4, 4},{17,17,17,17,17,17,14},
    {17,17,17,10,10, 4, 4},{17,17,21,21,10,10,17},{17,10, 4, 4,10,17,17},
    {17,10, 4, 4, 4, 4, 4},{31, 1, 2, 4, 8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
    {31,1,2,6,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
    {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,2,12}
};
static void pch(SDL_Renderer *r,char c,int x,int y,int s){
    int i=-1;
    if(c>='A'&&c<='Z')i=c-'A';
    else if(c>='a'&&c<='z')i=c-'a';
    else if(c>='0'&&c<='9')i=26+c-'0';
    if(i<0)return;
    for(int row=0;row<7;row++){Uint8 b=F5[i][row];
        for(int col=0;col<5;col++)if(b&(16>>col)){
            SDL_Rect p={x+col*s,y+row*s,s,s};SDL_RenderFillRect(r,&p);}}
}
static void pstr(SDL_Renderer *r,const char *s,int x,int y,int sc){
    for(int i=0;s[i];i++)pch(r,s[i],x+i*(5*sc+sc),y,sc);
}
static void pint(SDL_Renderer *r,int v,int x,int y,int sc){
    char b[16];snprintf(b,16,"%d",v);pstr(r,b,x,y,sc);
}

/* frame_count dans Character n'existe pas — on utilise hit_cooldown pour animer mort */
static SDL_Texture *htex2(const Character *c,int fc){
    if(c->state==STATE_DEAD)
        return (fc/8%2)?c->t_dead2:c->t_dead1;
    if(c->attacking) return c->t_attack;
    if(c->vx!=0)     return c->t_run;
    return c->t_stand;
}

void render_frame(Game *g){
    SDL_Renderer *r=g->renderer;

    /* fond blanc */
    SDL_SetRenderDrawColor(r,255,255,255,255);
    SDL_RenderClear(r);

    /* sol */
    SDL_SetRenderDrawColor(r,60,60,60,255);
    SDL_Rect gnd={0,GROUND_Y,WINDOW_W,3}; SDL_RenderFillRect(r,&gnd);

    /* plateformes */
    SDL_SetRenderDrawColor(r,100,100,200,255);
    for(int i=1;i<=3;i++){
        SDL_Rect p=g->plat[i].rect; SDL_RenderFillRect(r,&p);
        SDL_SetRenderDrawColor(r,140,140,230,255);
        SDL_RenderDrawLine(r,p.x,p.y,p.x+p.w,p.y);
        SDL_SetRenderDrawColor(r,100,100,200,255);
    }
    /* caisses */
    SDL_SetRenderDrawColor(r,150,90,30,255);
    for(int i=4;i<=6;i++){
        SDL_Rect p=g->plat[i].rect; SDL_RenderFillRect(r,&p);
        SDL_SetRenderDrawColor(r,190,120,50,255);
        SDL_RenderDrawLine(r,p.x,p.y,p.x+p.w,p.y+p.h);
        SDL_RenderDrawLine(r,p.x+p.w,p.y,p.x,p.y+p.h);
        SDL_SetRenderDrawColor(r,100,60,20,255);
        SDL_RenderDrawRect(r,&p);
        SDL_SetRenderDrawColor(r,150,90,30,255);
    }

    /* pièces */
    for(int i=0;i<MAX_COINS;i++){
        if(!g->coins[i].active)continue;
        int cy=(int)g->coins[i].y-(int)(sinf(g->coins[i].bob)*3);
        int cx=(int)g->coins[i].x;
        SDL_SetRenderDrawColor(r,255,200,0,255);
        for(int dy=-COIN_R;dy<=COIN_R;dy++)
            for(int dx=-COIN_R;dx<=COIN_R;dx++)
                if(dx*dx+dy*dy<=COIN_R*COIN_R)
                    SDL_RenderDrawPoint(r,cx+dx,cy+dy);
        SDL_SetRenderDrawColor(r,255,240,120,255);
        SDL_RenderDrawPoint(r,cx-2,cy-2);
        SDL_RenderDrawPoint(r,cx-3,cy-1);
    }

    /* ennemi */
    {
        const Character *c=&g->p2;
        SDL_Rect src={c->anim_frame*CELL_W,c->anim_row*CELL_H,CELL_W,CELL_H};
        SDL_Rect dst={(int)c->x,(int)c->y,c->w,c->h};
        SDL_RendererFlip fl=(c->facing<0)?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE;
        Uint8 al=(c->state==STATE_HURT&&(c->hit_cooldown/5)%2==0)?80:255;
        SDL_SetTextureAlphaMod(c->t_sheet,al);
        SDL_RenderCopyEx(r,c->t_sheet,&src,&dst,0,NULL,fl);
        SDL_SetTextureAlphaMod(c->t_sheet,255);
    }

    /* héros */
    {
        const Character *c=&g->p1;
        SDL_Texture *t=htex2(c,g->frame_count);
        if(t){
            SDL_Rect dst={(int)c->x,(int)c->y,c->w,c->h};
            SDL_RendererFlip fl=(c->facing<0)?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE;
            Uint8 al=(c->state==STATE_HURT&&(c->hit_cooldown/5)%2==0)?80:255;
            SDL_SetTextureAlphaMod(t,al);
            SDL_RenderCopyEx(r,t,NULL,&dst,0,NULL,fl);
            SDL_SetTextureAlphaMod(t,255);
        }
    }

    /* HUD — barres de vie */
    int bw=200,bh=14;
    /* P1 barre */
    SDL_SetRenderDrawColor(r,200,200,200,255);
    SDL_Rect b1bg={20,10,bw,bh}; SDL_RenderFillRect(r,&b1bg);
    float r1=(float)g->p1.hp/g->p1.max_hp;
    SDL_SetRenderDrawColor(r,(Uint8)(220*(1-r1)),(Uint8)(200*r1),30,255);
    SDL_Rect b1={(int)(20),10,(int)(bw*r1),bh}; SDL_RenderFillRect(r,&b1);
    SDL_SetRenderDrawColor(r,80,80,80,255); SDL_RenderDrawRect(r,&b1bg);
    /* P2 barre */
    SDL_SetRenderDrawColor(r,200,200,200,255);
    SDL_Rect b2bg={740,10,bw,bh}; SDL_RenderFillRect(r,&b2bg);
    float r2=(float)g->p2.hp/g->p2.max_hp;
    SDL_SetRenderDrawColor(r,(Uint8)(220*(1-r2)),(Uint8)(200*r2),30,255);
    SDL_Rect b2={740,10,(int)(bw*r2),bh}; SDL_RenderFillRect(r,&b2);
    SDL_SetRenderDrawColor(r,80,80,80,255); SDL_RenderDrawRect(r,&b2bg);

    /* cœurs */
    for(int i=0;i<10;i++){
        SDL_Rect hd={20+i*22,26,18,18};
        SDL_SetTextureColorMod(g->t_heart,i<g->p1.hp/10?220:150,
            i<g->p1.hp/10?40:150,i<g->p1.hp/10?60:150);
        SDL_RenderCopy(r,g->t_heart,NULL,&hd);
        SDL_Rect hd2={740+i*22,26,18,18};
        SDL_SetTextureColorMod(g->t_heart,i<g->p2.hp/10?220:150,
            i<g->p2.hp/10?40:150,i<g->p2.hp/10?60:150);
        SDL_RenderCopy(r,g->t_heart,NULL,&hd2);
    }
    SDL_SetTextureColorMod(g->t_heart,255,255,255);

    /* labels + scores */
    SDL_SetRenderDrawColor(r,50,100,220,255);
    pstr(r,"P1",20,46,2);
    pstr(r,"SCORE",20,62,2); pint(r,g->score1,20+6*12,62,2);

    SDL_SetRenderDrawColor(r,200,50,50,255);
    pstr(r,"P2",880,46,2);
    pstr(r,"SCORE",740,62,2); pint(r,g->score2,740+6*12,62,2);

    /* contrôles */
    SDL_SetRenderDrawColor(r,140,140,140,255);
    pstr(r,"ZQSD Z=JUMP SPACE=ATK",20,WINDOW_H-12,1);
    pstr(r,"ARROWS UP=JUMP ENTER=ATK",635,WINDOW_H-12,1);

    /* game over */
    if(g->game_over){
        SDL_SetRenderDrawColor(r,0,0,0,160);
        SDL_Rect pan={WINDOW_W/2-180,WINDOW_H/2-55,360,110};
        SDL_RenderFillRect(r,&pan);
        SDL_Color wc=(g->game_over==1)?(SDL_Color){50,100,220,255}:(SDL_Color){200,50,50,255};
        SDL_SetRenderDrawColor(r,wc.r,wc.g,wc.b,255);
        SDL_RenderDrawRect(r,&pan);
        pstr(r,g->game_over==1?"P1 WINS!":"P2 WINS!",WINDOW_W/2-58,WINDOW_H/2-38,3);
        SDL_SetRenderDrawColor(r,220,220,220,255);
        pstr(r,"PRESS R TO RESTART",WINDOW_W/2-78,WINDOW_H/2+5,2);
        char buf[32]; snprintf(buf,32,"P1:%d  P2:%d",g->score1,g->score2);
        SDL_SetRenderDrawColor(r,255,200,0,255);
        pstr(r,buf,WINDOW_W/2-60,WINDOW_H/2+28,2);
    }

    SDL_RenderPresent(r);
}
