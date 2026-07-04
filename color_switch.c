#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

/* ── Constants ───────────────────────────────────────────────── */
#define SW           600
#define SH           800
#define MAX_OBS       50
#define MAX_PARTS    300
#define NUM_COLORS     4
#define PLAYER_R      22.0f
#define OBS_R         38.0f

/* ── Game state ──────────────────────────────────────────────── */
typedef enum { GS_MENU, GS_PLAYING, GS_GAMEOVER } GameState;

/* ── Colour table (explicit RGBA — no named constants that may not exist) */
static const Color GCOLS[NUM_COLORS] = {
    {220,  60,  60, 255},   /* 0  RED    */
    { 60, 120, 220, 255},   /* 1  BLUE   */
    { 50, 200,  70, 255},   /* 2  GREEN  */
    {220, 200,  40, 255},   /* 3  YELLOW */
};
static const char *CNAMES[NUM_COLORS] = {"RED","BLUE","GREEN","YELLOW"};

/* ── Structs ─────────────────────────────────────────────────── */
typedef struct { float x, y, rotation; int colorIdx; bool active; } Obs;
typedef struct {
    float x, y, vx, vy, life, maxLife, size;
    Color color; bool active;
} Part;

/* ── Globals ─────────────────────────────────────────────────── */
static Obs   obs[MAX_OBS];
static int   obsN     = 0;
static Part  parts[MAX_PARTS];
static int   partHead = 0;

static GameState gState   = GS_MENU;
static float     gTime    = 0.0f;
static float     mTime    = 0.0f;   /* menu-only timer, reset on entry */
static int       score    = 0;
static int       hiscore  = 0;
static int       combo    = 0;
static float     obsSpeed = 220.0f;
static float     spawnT   = 0.0f;
static float     spawnD   = 2.2f;
static int       mOpt     = 0;

/* Player */
static float pX   = SW / 2.0f;
static float pY   = SH - 140.0f;
static int   pCol = 0;

/* FX */
static float hurtFlash  = 0.0f;
static float scoreFlash = 0.0f;
static int   lastEarned = 0;

/* ── Particle ring-buffer ────────────────────────────────────── */
static void SpawnPart(float x, float y, Color c, float vx, float vy) {
    int i    = partHead;
    partHead = (partHead + 1) % MAX_PARTS;
    parts[i].x = x;   parts[i].y  = y;
    parts[i].vx = vx; parts[i].vy = vy;
    parts[i].life = parts[i].maxLife = 0.45f + (float)(rand()%40)/100.0f;
    parts[i].size   = 2.5f + (float)(rand()%5);
    parts[i].color  = c;
    parts[i].active = true;
}

static void Burst(float x, float y, Color c, int n) {
    for (int k = 0; k < n; k++) {
        float a = (float)(rand()%62832)/10000.0f;
        float s = 2.0f + (float)(rand()%80)/10.0f;
        SpawnPart(x, y, c, cosf(a)*s, sinf(a)*s - 1.5f);
    }
}

/* ── Remove obstacle i ───────────────────────────────────────── */
static void RemObs(int i) {
    for (int j = i; j < obsN-1; j++) obs[j] = obs[j+1];
    obsN--;
}

/* ── FIX-1 + FIX-10: SpawnObstacle as proper static function, random X */
static void SpawnObs(void) {
    if (obsN >= MAX_OBS) return;
    float margin = OBS_R + 15.0f;
    obs[obsN].x        = margin + (float)(rand()%(int)(SW - 2.0f*margin));
    obs[obsN].y        = -(OBS_R + 10.0f);
    obs[obsN].rotation = (float)(rand()%360);
    obs[obsN].colorIdx = rand() % NUM_COLORS;
    obs[obsN].active   = true;
    obsN++;
}

/* ── FIX-1: ResetGame as proper static function ─────────────── */
static void ResetGame(void) {
    pX = SW/2.0f; pY = SH-140.0f; pCol = 0;
    score = 0; combo = 0;
    obsSpeed = 220.0f; spawnT = 0.0f; spawnD = 2.2f;
    gTime = 0.0f;           /* FIX-7 */
    hurtFlash = 0.0f; scoreFlash = 0.0f; lastEarned = 0;
    obsN = 0; partHead = 0;
    for (int i = 0; i < MAX_PARTS; i++) parts[i].active = false;
}

/* ── Draw spinning 4-colour segmented ring obstacle ─────────── */
static void DrawObstacle(const Obs *o) {
    float r   = OBS_R;
    float rot = o->rotation;
    Color ac  = GCOLS[o->colorIdx];

    /* Outer glow */
    Color gl = ac; gl.a = 55;
    DrawCircle((int)o->x, (int)o->y, (int)(r+14), gl);

    /* Dark ring track */
    DrawRing((Vector2){o->x,o->y}, r-7.0f, r+5.0f,
             0, 360, 36, (Color){22,22,42,220});

    /* 4 arcs: matching colour bright, others very dim */
    for (int seg = 0; seg < NUM_COLORS; seg++) {
        float sa = rot + seg*90.0f;
        Color sc;
        if (seg == o->colorIdx) {
            sc = GCOLS[seg];
        } else {
            sc = (Color){(unsigned char)(GCOLS[seg].r/5),
                         (unsigned char)(GCOLS[seg].g/5),
                         (unsigned char)(GCOLS[seg].b/5), 155};
        }
        DrawRing((Vector2){o->x,o->y}, r-7.0f, r+5.0f,
                 sa, sa+84.0f, 18, sc);
    }

    /* Inner dark fill */
    DrawCircle((int)o->x, (int)o->y, (int)(r-9.0f), (Color){12,12,28,245});

    /* Colour name */
    int tw = MeasureText(CNAMES[o->colorIdx], 11);
    DrawText(CNAMES[o->colorIdx], (int)(o->x-tw/2), (int)(o->y-6), 11, ac);
}

/* ══════════════════════════════════════════════════════════════ */
int main(void) {
    InitWindow(SW, SH, "COLOR SWITCH - Fixed Edition");
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));
    for (int i = 0; i < MAX_PARTS; i++) parts[i].active = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        gTime += dt;
        if (gState == GS_MENU) mTime += dt;   /* FIX-9: only advance while in menu */

        if (hurtFlash  > 0.0f) hurtFlash  -= dt*4.0f;
        if (scoreFlash > 0.0f) scoreFlash -= dt*3.0f;

        /* ── STATE MACHINE ──────────────────────────────── */
        switch (gState) {

        case GS_MENU:
            /* FIX-2: UP goes up, DOWN goes down */
            if (IsKeyPressed(KEY_DOWN)) mOpt = (mOpt+1)%2;
            if (IsKeyPressed(KEY_UP))   mOpt = (mOpt-1+2)%2;
            if (IsKeyPressed(KEY_ENTER)) {
                if (mOpt==0) { ResetGame(); gState=GS_PLAYING; }
                else         { CloseWindow(); return 0; }
            }
            break;

        case GS_PLAYING: {
            /* Change colour */
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_SPACE))
                pCol = (pCol+1) % NUM_COLORS;

            /* Player follows mouse X */
            pX = (float)GetMouseX();
            if (pX < PLAYER_R)      pX = PLAYER_R;
            if (pX > SW-PLAYER_R)   pX = SW-PLAYER_R;

            /* FIX-3 + FIX-11 + FIX-12: scale BOTH speed and delay BEFORE spawning */
            if      (score > 3000) { obsSpeed=490.0f; spawnD=0.65f; }
            else if (score > 2000) { obsSpeed=410.0f; spawnD=1.0f;  }
            else if (score > 1000) { obsSpeed=340.0f; spawnD=1.4f;  }
            else if (score >  500) { obsSpeed=280.0f; spawnD=1.8f;  }

            /* Spawn */
            spawnT += dt;
            if (spawnT >= spawnD) { spawnT=0.0f; SpawnObs(); }  /* FIX-11 */

            /* Update obstacles */
            for (int i = 0; i < obsN; i++) {
                obs[i].y        += obsSpeed * dt;
                obs[i].rotation += 110.0f  * dt;

                float dx = pX - obs[i].x;
                float dy = pY - obs[i].y;
                float d  = sqrtf(dx*dx + dy*dy);

                if (d < PLAYER_R + OBS_R - 8.0f) {
                    if (pCol == obs[i].colorIdx) {
                        /* Match! */
                        combo++;
                        float mult  = 1.0f + fminf((float)(combo-1)*0.5f, 3.0f);
                        lastEarned  = (int)(100.0f * mult);
                        score      += lastEarned;
                        if (score > hiscore) hiscore = score;
                        scoreFlash  = 1.0f;
                        Burst(obs[i].x, obs[i].y, GCOLS[obs[i].colorIdx], 30);
                        RemObs(i); i--;
                    } else {
                        /* Wrong colour -> game over */
                        if (score > hiscore) hiscore = score;
                        hurtFlash = 1.2f;
                        Burst(pX, pY, (Color){220,50,50,255}, 45);
                        gState = GS_GAMEOVER;
                    }
                }
                /* FIX-4: remove obstacles that passed bottom of screen */
                else if (obs[i].y - OBS_R > SH) {
                    RemObs(i); i--;
                    combo = 0;   /* dodged/missed -> combo resets */
                }
            }

            if (IsKeyPressed(KEY_P)) { mTime=0.0f; gState=GS_MENU; }
            break;
        }

        case GS_GAMEOVER:
            if (IsKeyPressed(KEY_R))     { ResetGame(); gState=GS_PLAYING; }
            if (IsKeyPressed(KEY_ENTER)) { mTime=0.0f;  gState=GS_MENU;   }
            break;
        }

        /* Update particles */
        for (int i = 0; i < MAX_PARTS; i++) {
            if (!parts[i].active) continue;
            parts[i].x    += parts[i].vx * dt*60.0f;
            parts[i].y    += parts[i].vy * dt*60.0f;
            parts[i].vy   += 0.09f * dt*60.0f;
            parts[i].life -= dt*2.1f;
            if (parts[i].life <= 0.0f) parts[i].active = false;
        }

        /* ═══════════════════ DRAW ══════════════════════════ */
        BeginDrawing();

        /* FIX-6: one gradient call instead of 800 DrawLine calls */
        DrawRectangleGradientV(0, 0, SW, SH,
                               (Color){ 8,10,28,255},
                               (Color){18,22,55,255});

        /* Subtle grid for depth */
        for (int gx=0; gx<SW; gx+=60) DrawLine(gx,0,gx,SH,(Color){255,255,255,5});
        for (int gy=0; gy<SH; gy+=60) DrawLine(0,gy,SW,gy,(Color){255,255,255,5});

        /* Particles */
        for (int i = 0; i < MAX_PARTS; i++) {
            if (!parts[i].active) continue;
            float  a = parts[i].life / parts[i].maxLife;
            Color  c = parts[i].color;
            c.a = (unsigned char)(a*230.0f);
            DrawCircle((int)parts[i].x, (int)parts[i].y, parts[i].size*a, c);
        }

        /* Obstacles */
        for (int i = 0; i < obsN; i++) DrawObstacle(&obs[i]);

        /* Player — FIX-8: only render during PLAYING */
        if (gState == GS_PLAYING) {
            Color pc = GCOLS[pCol];
            /* Glow halo */
            Color gl = pc; gl.a = 65;
            DrawCircle((int)pX, (int)pY, (int)(PLAYER_R+18), gl);
            /* Body */
            DrawCircle((int)pX, (int)pY, (int)PLAYER_R, pc);
            /* Spinning 4-segment ring showing all colours; current one bright */
            for (int seg = 0; seg < NUM_COLORS; seg++) {
                float sa = gTime*60.0f + seg*90.0f;
                Color sc;
                if (seg == pCol) {
                    sc = GCOLS[seg];
                } else {
                    sc = (Color){(unsigned char)(GCOLS[seg].r/4),
                                 (unsigned char)(GCOLS[seg].g/4),
                                 (unsigned char)(GCOLS[seg].b/4), 135};
                }
                DrawRing((Vector2){pX,pY}, PLAYER_R+5.0f, PLAYER_R+11.0f,
                         sa, sa+84.0f, 12, sc);
            }
            /* Specular dot */
            DrawCircle((int)(pX-5),(int)(pY-8),(int)(PLAYER_R*0.22f),(Color){255,255,255,150});
            /* White centre */
            DrawCircle((int)pX,(int)pY,(int)(PLAYER_R*0.28f),WHITE);
        }

        /* ── HUD (playing only) ─────────────────────────── */
        if (gState == GS_PLAYING) {
            DrawRectangle(0,0,SW,68,(Color){0,0,0,115});

            /* Score — centred */
            char sbuf[16]; snprintf(sbuf,sizeof(sbuf),"%d",score);
            int stw = MeasureText(sbuf,42);
            DrawText(sbuf, SW/2-stw/2, 6, 42, WHITE);
            DrawText(TextFormat("BEST: %d",hiscore),
                     SW/2-40, 52, 13, (Color){255,220,80,190});

            /* Combo */
            if (combo > 1) {
                char cbuf[20]; snprintf(cbuf,sizeof(cbuf),"COMBO x%d",combo);
                int ctw = MeasureText(cbuf,20);
                DrawText(cbuf, SW/2-ctw/2, 74, 20, (Color){255,220,50,230});
            }

            /* Colour indicator box (right) */
            DrawRectangleRounded((Rectangle){(float)(SW-82),82.0f,72.0f,72.0f},
                                 0.2f,4,(Color){0,0,0,160});
            DrawRectangleRounded((Rectangle){(float)(SW-78),86.0f,64.0f,64.0f},
                                 0.2f,4,GCOLS[pCol]);
            DrawText("NOW", SW-78+32-MeasureText("NOW",11)/2, 90, 11, WHITE);
            DrawText(CNAMES[pCol],
                     SW-78+32-MeasureText(CNAMES[pCol],10)/2, 130, 10, WHITE);

            /* Next colour preview */
            DrawText("NEXT", SW-66, 160, 11, LIGHTGRAY);
            DrawRectangleRounded(
                (Rectangle){(float)(SW-78),176.0f,64.0f,22.0f},
                0.3f,4,GCOLS[(pCol+1)%NUM_COLORS]);

            /* Score earn popup */
            if (scoreFlash > 0.0f && lastEarned > 0) {
                char ep[16]; snprintf(ep,sizeof(ep),"+%d",lastEarned);
                int  etw = MeasureText(ep,28);
                DrawText(ep, (int)pX-etw/2, (int)pY-58, 28,
                         (Color){80,255,80,(unsigned char)(scoreFlash*255)});
            }

            /* Controls hint */
            DrawText("CLICK/SPACE: change colour  |  P: menu",
                     SW/2-MeasureText("CLICK/SPACE: change colour  |  P: menu",12)/2,
                     SH-16,12,(Color){200,200,200,100});
        }

        /* Hurt flash */
        if (hurtFlash > 0.0f)
            DrawRectangle(0,0,SW,SH,
                (Color){220,20,20,(unsigned char)(hurtFlash*100)});

        /* ── MENU overlay ───────────────────────────────── */
        if (gState == GS_MENU) {
            DrawRectangle(0,0,SW,SH,(Color){0,0,0,188});

            float tb = sinf(mTime*3.0f)*5.0f;
            const char *title = "COLOR SWITCH";
            int ttw = MeasureText(title,52);
            DrawText(title, SW/2-ttw/2+2, (int)(118+tb), 52, (Color){0,0,0,110});
            DrawText(title, SW/2-ttw/2,   (int)(116+tb), 52, WHITE);

            const char *sub = "Match colours to survive!";
            int stw2 = MeasureText(sub,18);
            DrawText(sub, SW/2-stw2/2, (int)(178+tb), 18, LIGHTGRAY);

            /* Animated preview player */
            int   pc2 = (int)(mTime*1.8f) % NUM_COLORS;
            float py2 = 290.0f + sinf(mTime*4.0f)*10.0f;
            Color pc2c = GCOLS[pc2];
            Color gl2  = pc2c; gl2.a = 60;
            DrawCircle(SW/2,(int)py2,50,gl2);
            DrawCircle(SW/2,(int)py2,34,pc2c);
            for (int seg=0;seg<NUM_COLORS;seg++){
                float sa=mTime*60.0f+seg*90.0f;
                DrawRing((Vector2){(float)SW/2,py2},42.0f,48.0f,sa,sa+84.0f,12,
                    (Color){GCOLS[seg].r/2,GCOLS[seg].g/2,GCOLS[seg].b/2,175});
            }
            DrawCircle(SW/2,(int)py2,11,WHITE);

            /* Menu items */
            const char *items[]={"START GAME","EXIT"};
            for (int i=0;i<2;i++){
                bool  sel=(i==mOpt);
                Color col=sel?(Color){255,220,50,255}:(Color){200,200,200,220};
                int   itw=MeasureText(items[i],30);
                if (sel){
                    DrawRectangleRounded(
                        (Rectangle){(float)(SW/2-itw/2-22),(float)(428+i*56-5),
                                    (float)(itw+44),40.0f},0.35f,4,(Color){255,220,50,22});
                    DrawText(">",SW/2-itw/2-36,428+i*56,30,col);
                    DrawText("<",SW/2+itw/2+10,428+i*56,30,col);
                }
                DrawText(items[i],SW/2-itw/2,428+i*56,30,col);
            }

            if (hiscore>0)
                DrawText(TextFormat("BEST: %d",hiscore),
                         SW/2-MeasureText(TextFormat("BEST: %d",hiscore),18)/2,
                         578,18,(Color){255,220,80,220});

            DrawText("Move mouse to dodge  |  Click to switch colour",
                     SW/2-MeasureText("Move mouse to dodge  |  Click to switch colour",12)/2,
                     614,12,(Color){155,155,155,180});
            DrawText("ENTER to select",
                     SW/2-MeasureText("ENTER to select",14)/2,
                     636,14,LIGHTGRAY);
        }

        /* ── GAME OVER overlay ──────────────────────────── */
        if (gState == GS_GAMEOVER) {
            DrawRectangle(0,0,SW,SH,(Color){0,0,0,195});

            /* Pulsing rings — FIX-7: gTime resets on new game so phase is always fresh */
            float er = 75.0f + sinf(gTime*9.0f)*15.0f;
            DrawCircleLines(SW/2, SH/2-110, er,
                (Color){220,60,60,(unsigned char)(140+55*sinf(gTime*7.0f))});
            DrawCircleLines(SW/2, SH/2-110, er*0.6f,
                (Color){255,120,40,(unsigned char)(120+55*sinf(gTime*7.0f+1.0f))});

            const char *go="GAME OVER"; int gtw=MeasureText(go,54);
            DrawText(go,SW/2-gtw/2+2,272,54,(Color){0,0,0,100});
            DrawText(go,SW/2-gtw/2,  270,54,(Color){220,60,60,255});

            DrawText(TextFormat("SCORE: %d",score),
                     SW/2-MeasureText(TextFormat("SCORE: %d",score),32)/2,350,32,WHITE);
            DrawText(TextFormat("BEST:  %d",hiscore),
                     SW/2-MeasureText(TextFormat("BEST:  %d",hiscore),22)/2,394,22,
                     (Color){255,220,80,255});
            DrawText(TextFormat("COMBO: x%d",combo>0?combo:1),
                     SW/2-MeasureText("COMBO: x00",18)/2,428,18,
                     (Color){180,220,255,200});

            DrawRectangleRounded(
                (Rectangle){(float)(SW/2-132),480.0f,264.0f,44.0f},
                0.3f,4,(Color){50,200,80,28});
            DrawText("R - Play Again",
                     SW/2-MeasureText("R - Play Again",24)/2,488,24,
                     (Color){80,230,100,255});
            DrawText("ENTER - Main Menu",
                     SW/2-MeasureText("ENTER - Main Menu",16)/2,540,16,LIGHTGRAY);
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}