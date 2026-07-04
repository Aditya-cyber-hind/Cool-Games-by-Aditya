#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#define SW              800
#define SH              600
#define MAX_BALLOONS     35
#define MAX_PARTICLES   400
#define MAX_CLOUDS       12
#define MAX_POPUPS       24
#define MAX_LIVES         5
#define COMBO_WINDOW      2.8f   /* wider window = less frustrating */
#define NEAR_MISS_DIST   35.0f   /* FIX-3: reduced from 55 - less punishing */
#define MAX_COMBO_MULT    4.0f
#define COMBO_MULT_STEP   0.10f
#define NUM_BTYPES        9
#define ESCAPE_WARN_TIME  0.4f   /* FIX-5: seconds a balloon flashes before escaping */

typedef enum { GS_MENU, GS_PLAYING, GS_PAUSED, GS_GAMEOVER } GameState;

typedef struct {
    Color       color;
    Color       shineColor;
    int         points;
    float       radiusMod;
    float       spawnWeight;
    bool        rare;
    const char *label;
    float       speedMult; /* FIX-4: rare balloons move slower */
} BalloonType;

static const BalloonType BTYPES[NUM_BTYPES] = {
    { {220, 60,  60, 255}, {255,200,200,180},  50,  0.0f, 20.0f, false, "",     1.00f },
    { {230,130,  30, 255}, {255,220,180,180},  40,  0.0f, 18.0f, false, "",     1.00f },
    { {220,210,  40, 255}, {255,255,200,180},  30,  0.0f, 16.0f, false, "",     1.00f },
    { { 50,200,  80, 255}, {180,255,200,180},  20,  0.0f, 14.0f, false, "",     1.00f },
    { { 60,120, 220, 255}, {180,200,255,180},  10,  0.0f, 12.0f, false, "",     1.00f },
    { {140, 60, 200, 255}, {220,180,255,180},   5,  0.0f, 10.0f, false, "",     1.00f },
    { {230, 80, 180, 255}, {255,200,230,180}, 100,  5.0f,  2.5f, true,  "+100", 0.65f },
    { {220,180,  30, 255}, {255,240,160,180}, 200, 10.0f,  1.0f, true,  "+200", 0.55f },
    { { 20,220, 220, 255}, {180,255,255,180}, 150,  8.0f,  1.5f, true,  "+150", 0.60f },
};

static float totalWeight = 0.0f;

typedef struct {
    float x, y, radius, speed;
    float swayOffset, swaySpeed, swayAmp;
    float wobble, age;
    float escapeTimer; /* FIX-5: counts up when near top */
    bool  nearEscape;
    int   typeIdx;
    bool  active;
} Balloon;

typedef struct {
    float x, y, vx, vy;
    float life, maxLife, size;
    Color color;
    int   shape;
    bool  active;
} Particle;

typedef struct { float x, y, size, speed, alpha; } Cloud;

typedef struct {
    float x, y, life;
    int   value;
    Color color;
    bool  active;
} Popup;

static Balloon   balloons[MAX_BALLOONS];
static Particle  particles[MAX_PARTICLES];
static Cloud     clouds[MAX_CLOUDS];
static Popup     popups[MAX_POPUPS];
static int       popupHead = 0;

static GameState gameState      = GS_MENU;
static float     gameTime       = 0.0f;
static float     menuTime       = 0.0f;
static float     bgHue          = 195.0f;
static int       score          = 0;
static int       highScore      = 0;
static int       lives          = MAX_LIVES;
static int       combo          = 0;
static float     comboMult      = 1.0f;
static float     comboTimer     = 0.0f;
static float     spawnTimer     = 0.0f;
static float     gameSpeed      = 1.0f;
static int       menuOption     = 0;
static int       level          = 1;
static float     levelBanner    = 0.0f;
static int       balloonsPopped = 0;
static float     hurtFlash      = 0.0f; /* FIX-12: red screen flash on life loss */
static bool      graceUsed      = false;/* FIX-7: first escape is a warning only */

static int RandomBalloonType(void) {
    float r   = (float)(rand() % 100000) / 100000.0f * totalWeight;
    float acc = 0.0f;
    for (int i = 0; i < NUM_BTYPES; i++) {
        acc += BTYPES[i].spawnWeight;
        if (r < acc) return i;
    }
    return 0;
}

static int pHead = 0;
static void SpawnParticle(float x, float y, Color col, float vx, float vy) {
    int i       = pHead;
    pHead       = (pHead + 1) % MAX_PARTICLES;
    particles[i].x       = x;  particles[i].y   = y;
    particles[i].vx      = vx; particles[i].vy  = vy;
    particles[i].life    = 0.50f + (float)(rand() % 35) / 100.0f;
    particles[i].maxLife = particles[i].life;
    particles[i].size    = 2.5f + (float)(rand() % 5);
    particles[i].color   = col;
    particles[i].shape   = rand() % 2;
    particles[i].active  = true;
}

static void BurstParticles(float x, float y, Color col, int n) {
    for (int k = 0; k < n; k++) {
        float ang = (float)(rand() % 62832) / 10000.0f;
        float spd = 1.8f + (float)(rand() % 80) / 10.0f;
        SpawnParticle(x, y, col, cosf(ang)*spd, sinf(ang)*spd - 1.2f);
    }
}

static void SpawnPopup(float x, float y, int value, Color col) {
    int i        = popupHead;
    popupHead    = (popupHead + 1) % MAX_POPUPS;
    popups[i].x  = x;  popups[i].y     = y;
    popups[i].value = value;
    popups[i].life  = 1.3f;
    popups[i].color = col;
    popups[i].active = true;
}

static void SpawnBalloon(void) {
    for (int i = 0; i < MAX_BALLOONS; i++) {
        if (balloons[i].active) continue;
        int t = RandomBalloonType();
        balloons[i].x           = 30.0f + (float)(rand() % (SW - 60));
        balloons[i].y           = (float)SH + 30.0f;
        balloons[i].radius      = 18.0f + BTYPES[t].radiusMod + (float)(rand() % 6);
        /* FIX-4: apply per-type speed multiplier */
        balloons[i].speed       = (38.0f + (float)(rand() % 52)) * gameSpeed * BTYPES[t].speedMult;
        balloons[i].swayOffset  = (float)(rand() % 62832) / 10000.0f;
        balloons[i].swaySpeed   = 2.0f  + (float)(rand() % 35) / 10.0f;
        balloons[i].swayAmp     = 0.35f + (float)(rand() % 9)  / 10.0f;
        balloons[i].typeIdx     = t;
        balloons[i].wobble      = 1.22f;
        balloons[i].age         = 0.0f;
        balloons[i].escapeTimer = 0.0f;
        balloons[i].nearEscape  = false;
        balloons[i].active      = true;
        break;
    }
}

static void ResetGame(void) {
    score = 0; lives = MAX_LIVES; combo = 0; comboMult = 1.0f;
    comboTimer = 0.0f; gameSpeed = 1.0f; level = 1; levelBanner = 0.0f;
    balloonsPopped = 0; gameTime = 0.0f; spawnTimer = 0.0f;
    hurtFlash = 0.0f; graceUsed = false;
    pHead = 0; popupHead = 0;
    menuTime = 0.0f; /* FIX-9: reset so menu balloons don't phase-skip */
    for (int i = 0; i < MAX_BALLOONS; i++)  balloons[i].active  = false;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
    for (int i = 0; i < MAX_POPUPS; i++)    popups[i].active    = false;
}

/* FIX-10: seamless sky - use DrawRectangleGradientV */
static Color HSVtoRGB(float h, float s, float v) {
    h = fmodf(h, 360.0f);
    float c2 = v*s, x = c2*(1.0f-fabsf(fmodf(h/60.0f,2.0f)-1.0f)), m = v-c2;
    float r=0,g=0,b=0;
    if      (h< 60){r=c2;g=x; b=0; }
    else if (h<120){r=x; g=c2;b=0; }
    else if (h<180){r=0; g=c2;b=x; }
    else if (h<240){r=0; g=x; b=c2;}
    else if (h<300){r=x; g=0; b=c2;}
    else           {r=c2;g=0; b=x; }
    return (Color){(unsigned char)((r+m)*255),(unsigned char)((g+m)*255),(unsigned char)((b+m)*255),255};
}

/* FIX-10: single DrawRectangleGradientV call - no seams, no band artifacts */
static void DrawSkyGradient(float hue) {
    Color top = HSVtoRGB(hue,        0.52f, 0.90f);
    Color bot = HSVtoRGB(hue + 38.0f, 0.30f, 0.99f);
    DrawRectangleGradientV(0, 0, SW, SH, top, bot);
}

static void DrawBalloon(const Balloon *b) {
    Color c  = BTYPES[b->typeIdx].color;
    Color sh = BTYPES[b->typeIdx].shineColor;
    float sx = 1.0f + (b->wobble - 1.0f) * 0.55f;
    float sy = 1.0f - (b->wobble - 1.0f) * 0.55f;
    float rw = b->radius * sx, rh = b->radius * sy;

    /* FIX-5: flash red/white when near escape */
    if (b->nearEscape) {
        float t = b->escapeTimer / ESCAPE_WARN_TIME;
        float blink = sinf(t * 25.0f);
        if (blink > 0.0f) {
            DrawEllipse((int)b->x,(int)b->y,(int)(rw+4),(int)(rh+4),
                        (Color){255,60,60,160});
        }
    }

    DrawEllipse((int)(b->x+5),(int)(b->y+5),(int)rw,(int)rh,(Color){0,0,0,35});
    DrawEllipse((int)b->x,(int)b->y,(int)rw,(int)rh,c);
    DrawEllipse((int)(b->x-rw*0.28f),(int)(b->y-rh*0.30f),(int)(rw*0.36f),(int)(rh*0.20f),sh);
    DrawTriangle((Vector2){b->x-3.0f,b->y+rh+1.0f},(Vector2){b->x,b->y+rh},(Vector2){b->x+3.0f,b->y+rh+1.0f},c);
    DrawLineEx((Vector2){b->x,b->y+rh+2.0f},(Vector2){b->x-2.0f,b->y+rh+24.0f},1.2f,(Color){150,150,150,180});
    if (BTYPES[b->typeIdx].rare && BTYPES[b->typeIdx].label[0]) {
        int tw = MeasureText(BTYPES[b->typeIdx].label, 13);
        DrawText(BTYPES[b->typeIdx].label,(int)(b->x-tw/2),(int)(b->y-7),13,WHITE);
    }
    if (b->typeIdx == 7) {
        float pulse = 1.0f + 0.18f*sinf(b->age*7.0f);
        unsigned char ra = (unsigned char)(110 + 110.0f*sinf(b->age*7.0f));
        DrawCircleLines((int)b->x,(int)b->y,b->radius*pulse+5.0f,(Color){220,180,30,ra});
    }
    if (b->typeIdx == 8) {
        for (int k=0;k<6;k++){
            float a=b->age*3.0f+(float)k*1.047f;
            DrawCircle((int)(b->x+cosf(a)*(b->radius+5.0f)),
                       (int)(b->y+sinf(a)*(b->radius+5.0f)),2,(Color){20,220,220,180});
        }
    }
}

static void DrawCloud(const Cloud *c) {
    unsigned char a = (unsigned char)(c->alpha*255.0f);
    Color cc = {255,255,255,a};
    DrawCircle((int)c->x,(int)c->y,c->size,cc);
    DrawCircle((int)(c->x-c->size*0.45f),(int)(c->y+c->size*0.16f),c->size*0.70f,cc);
    DrawCircle((int)(c->x+c->size*0.45f),(int)(c->y+c->size*0.16f),c->size*0.70f,cc);
    DrawCircle((int)(c->x-c->size*0.20f),(int)(c->y-c->size*0.22f),c->size*0.54f,cc);
    DrawCircle((int)(c->x+c->size*0.20f),(int)(c->y-c->size*0.22f),c->size*0.54f,cc);
}

static void DrawHeart(int cx, int cy, int size, Color col) {
    float r  = (float)size * 0.55f;
    int   ri = (int)(r / 2.0f);
    int   qi = (int)(r / 4.0f);
    DrawCircle(cx - ri, cy - qi, r * 0.62f, col);
    DrawCircle(cx + ri, cy - qi, r * 0.62f, col);
    DrawTriangle(
        (Vector2){(float)(cx-size),(float)cy},
        (Vector2){(float)(cx+size),(float)cy},
        (Vector2){(float)cx,      (float)(cy+size*1.1f)}, col);
}

int main(void) {
    InitWindow(SW, SH, "BALLOON POPPER - Maximum Edition v3");
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));

    totalWeight = 0.0f;
    for (int i = 0; i < NUM_BTYPES; i++) totalWeight += BTYPES[i].spawnWeight;

    for (int i = 0; i < MAX_CLOUDS; i++){
        clouds[i].x     = (float)(rand() % SW);
        clouds[i].y     = 28.0f + (float)(rand() % (SH/2 - 50));
        clouds[i].size  = 24.0f + (float)(rand() % 56);
        clouds[i].speed = 11.0f + (float)(rand() % 30);
        clouds[i].alpha = 0.50f + (float)(rand() % 45) / 100.0f;
    }
    for (int i = 0; i < MAX_BALLOONS;  i++) balloons[i].active  = false;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
    for (int i = 0; i < MAX_POPUPS;    i++) popups[i].active    = false;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        gameTime += dt;

        /* FIX-8: bgHue advances on ALL states so sky always animates */
        bgHue = fmodf(bgHue + dt * 1.8f, 360.0f);
        if (gameState == GS_MENU) menuTime += dt;

        /* Clouds */
        for (int i = 0; i < MAX_CLOUDS; i++){
            clouds[i].x -= clouds[i].speed * dt;
            if (clouds[i].x + clouds[i].size * 1.6f < 0.0f){
                clouds[i].x    = (float)SW + clouds[i].size;
                clouds[i].y    = 28.0f + (float)(rand() % (SH/2 - 50));
                clouds[i].alpha = 0.50f + (float)(rand() % 45) / 100.0f;
            }
        }

        /* Hurt flash decay */
        if (hurtFlash > 0.0f) hurtFlash -= dt * 3.5f;

        /* Combo countdown */
        if (comboTimer > 0.0f){
            comboTimer -= dt;
            if (comboTimer <= 0.0f){ comboTimer=0.0f; combo=0; comboMult=1.0f; }
        }

        switch (gameState){

        case GS_MENU:
            if (IsKeyPressed(KEY_DOWN)) menuOption = (menuOption+1)%2;
            if (IsKeyPressed(KEY_UP))   menuOption = (menuOption-1+2)%2;
            if (IsKeyPressed(KEY_ENTER)){
                if (menuOption==0){ ResetGame(); gameState=GS_PLAYING; }
                else { CloseWindow(); return 0; }
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
                Vector2 m = GetMousePosition();
                if (m.y>332&&m.y<382){ ResetGame(); gameState=GS_PLAYING; }
                if (m.y>388&&m.y<438){ CloseWindow(); return 0; }
            }
            break;

        case GS_PLAYING:{
            /* FIX-2: gentler spawn curve */
            spawnTimer += dt;
            float interval = 0.72f / gameSpeed;  /* was 0.52 - much less flooding */
            if (spawnTimer >= interval){ spawnTimer=0.0f; SpawnBalloon(); }

            /* Level thresholds - FIX-2: reduced gameSpeed caps */
            {
                int prev = level;
                if      (score > 8000){ level=5; gameSpeed=2.2f; } /* was 2.8 */
                else if (score > 4000){ level=4; gameSpeed=1.8f; } /* was 2.2 */
                else if (score > 2000){ level=3; gameSpeed=1.5f; } /* was 1.7 */
                else if (score >  800){ level=2; gameSpeed=1.25f;}/* was 1.35 */
                if (level != prev){
                    levelBanner = 2.6f;
                    /* FIX-6: restore 1 life on level up (max 5) */
                    if (level % 2 == 0 && lives < MAX_LIVES){
                        lives++;
                        SpawnPopup((float)SW/2, (float)SH/2, 0,
                                   (Color){255,100,100,255});
                    }
                }
            }
            if (levelBanner > 0.0f) levelBanner -= dt;

            /* Click */
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
                Vector2 m   = GetMousePosition();
                bool    hit = false;
                float   nearD = 999999.0f;
                for (int i = 0; i < MAX_BALLOONS; i++){
                    if (!balloons[i].active) continue;
                    float dx = m.x-balloons[i].x, dy = m.y-balloons[i].y;
                    float d  = sqrtf(dx*dx+dy*dy);
                    if (d < nearD) nearD = d;
                    if (!hit && d < balloons[i].radius){
                        combo++;
                        comboTimer = COMBO_WINDOW;
                        comboMult  = 1.0f + (float)combo * COMBO_MULT_STEP;
                        if (comboMult > MAX_COMBO_MULT) comboMult = MAX_COMBO_MULT;
                        int earned = (int)((float)BTYPES[balloons[i].typeIdx].points * comboMult);
                        score  += earned;
                        if (score > highScore) highScore = score;
                        balloonsPopped++;
                        BurstParticles(balloons[i].x, balloons[i].y,
                                       BTYPES[balloons[i].typeIdx].color, 24);
                        SpawnPopup(balloons[i].x, balloons[i].y-22, earned,
                                   BTYPES[balloons[i].typeIdx].color);
                        balloons[i].active = false;
                        hit = true;
                    }
                }
                /* FIX-3: reduced near-miss radius, no penalty at combo==0 */
                if (!hit && nearD < NEAR_MISS_DIST && combo > 0){
                    combo=0; comboMult=1.0f; comboTimer=0.0f;
                }
            }

            /* Update balloons */
            bool justDied = false;
            for (int i = 0; i < MAX_BALLOONS; i++){
                if (!balloons[i].active) continue;
                balloons[i].age += dt;
                balloons[i].wobble = 1.0f
                    + 0.20f * sinf(balloons[i].age*13.0f)
                            * expf(-balloons[i].age*4.5f);
                balloons[i].x += sinf(gameTime * balloons[i].swaySpeed
                                      + balloons[i].swayOffset)
                                  * balloons[i].swayAmp;
                balloons[i].y -= balloons[i].speed * dt;

                /* FIX-5: enter escape-warning zone when near top */
                if (balloons[i].y - balloons[i].radius < 60.0f && !balloons[i].nearEscape){
                    balloons[i].nearEscape  = true;
                    balloons[i].escapeTimer = 0.0f;
                }
                if (balloons[i].nearEscape){
                    balloons[i].escapeTimer += dt;
                }

                if (balloons[i].y + balloons[i].radius < 0.0f){
                    balloons[i].active = false;
                    combo=0; comboMult=1.0f; comboTimer=0.0f;

                    /* FIX-7: first escape is grace - resets combo only, no life lost */
                    if (!graceUsed){
                        graceUsed = true;
                        SpawnPopup(balloons[i].x, 40.0f, 0,
                                   (Color){255,200,50,255}); /* "warning" colour */
                    } else {
                        lives--;
                        hurtFlash = 1.0f; /* FIX-12 */
                        if (lives <= 0){ lives=0; justDied=true; }
                    }
                }
            }
            if (justDied) gameState = GS_GAMEOVER;

            /* Particles */
            for (int i = 0; i < MAX_PARTICLES; i++){
                if (!particles[i].active) continue;
                particles[i].x  += particles[i].vx * dt * 60.0f;
                particles[i].y  += particles[i].vy * dt * 60.0f;
                particles[i].vy += 0.07f * dt * 60.0f;
                particles[i].life -= dt * 1.9f;
                if (particles[i].life <= 0.0f) particles[i].active = false;
            }

            /* Popups */
            for (int i = 0; i < MAX_POPUPS; i++){
                if (!popups[i].active) continue;
                popups[i].y    -= 44.0f * dt;
                popups[i].life -= dt;
                if (popups[i].life <= 0.0f) popups[i].active = false;
            }

            if (IsKeyPressed(KEY_P)) gameState = GS_PAUSED;
            break;
        }

        case GS_PAUSED:
            if (IsKeyPressed(KEY_P)) gameState = GS_PLAYING;
            break;

        case GS_GAMEOVER:
            if (IsKeyPressed(KEY_R))     { ResetGame(); gameState=GS_PLAYING; }
            if (IsKeyPressed(KEY_ENTER)) { gameState=GS_MENU; }
            break;
        }

        /* ═══ DRAW ═══ */
        BeginDrawing();

        DrawSkyGradient(bgHue); /* FIX-10: seamless gradient */

        for (int i = 0; i < MAX_CLOUDS; i++) DrawCloud(&clouds[i]);
        for (int i = 0; i < MAX_BALLOONS; i++)
            if (balloons[i].active) DrawBalloon(&balloons[i]);

        /* Particles */
        for (int i = 0; i < MAX_PARTICLES; i++){
            if (!particles[i].active) continue;
            float alpha = particles[i].life / particles[i].maxLife;
            Color c = particles[i].color; c.a = (unsigned char)(alpha*235.0f);
            float sz = particles[i].size * (0.4f + 0.6f*alpha);
            if (particles[i].shape==0){
                DrawCircle((int)particles[i].x,(int)particles[i].y,sz,c);
            } else {
                DrawRectanglePro(
                    (Rectangle){particles[i].x,particles[i].y,sz*2.2f,sz*0.9f},
                    (Vector2){sz*1.1f,sz*0.45f}, particles[i].life*210.0f, c);
            }
        }

        /* Popups */
        for (int i = 0; i < MAX_POPUPS; i++){
            if (!popups[i].active) continue;
            float alpha = popups[i].life/1.3f;
            if (alpha > 1.0f) alpha = 1.0f;
            /* FIX-6: value==0 means life-restore popup */
            if (popups[i].value == 0){
                const char *hp = "+LIFE!";
                int tw = MeasureText(hp,20);
                Color hc = {220,60,60,(unsigned char)(alpha*255)};
                DrawText(hp,(int)(popups[i].x-tw/2),(int)popups[i].y,20,hc);
            } else {
                char buf[16]; snprintf(buf,sizeof(buf),"+%d",popups[i].value);
                int tw = MeasureText(buf,24);
                Color col = popups[i].color; col.a=(unsigned char)(alpha*255.0f);
                DrawText(buf,(int)(popups[i].x-tw/2)+1,(int)popups[i].y+1,
                         24,(Color){0,0,0,(unsigned char)(alpha*120.0f)});
                DrawText(buf,(int)(popups[i].x-tw/2),(int)popups[i].y,24,col);
            }
        }

        /* HUD */
        DrawRectangle(0,0,SW,56,(Color){0,0,0,115});
        /* FIX-11: fixed-width score rendering so text doesn't drift */
        DrawText(TextFormat("SCORE"), 12, 8, 14, (Color){180,180,180,200});
        DrawText(TextFormat("%06d", score), 12, 24, 22, WHITE);
        DrawText(TextFormat("BEST  %06d", highScore), 12, 40, 11, (Color){255,220,80,180});

        for (int i = 0; i < MAX_LIVES; i++){
            Color hc = (i < lives) ? (Color){220,60,60,255} : (Color){70,35,35,130};
            DrawHeart(SW-28-i*36, 24, 11, hc);
        }

        DrawText(TextFormat("LVL %d", level), SW/2-26, 8, 20, (Color){255,240,100,255});
        DrawText(TextFormat("x%d", balloonsPopped), SW/2-18, 32, 13, (Color){190,215,255,170});

        /* Grace indicator on first life */
        if (!graceUsed){
            DrawText("GRACE", SW/2-22, 44, 10, (Color){255,200,50,180});
        }

        /* COMBO STREAK */
        if (combo >= 1){
            float frac = comboTimer / COMBO_WINDOW;
            if (frac<0.0f) frac=0.0f;
            if (frac>1.0f) frac=1.0f;

            Color barCol;
            if      (frac > 0.55f) barCol=(Color){ 55,220, 75,230};
            else if (frac > 0.25f) barCol=(Color){240,195, 25,230};
            else                   barCol=(Color){225, 55, 35,230};

            float pulseFreq = 3.5f + (1.0f-frac)*14.0f;
            float pulseMag  = 0.15f + (1.0f-frac)*0.20f;
            float pa        = 1.0f - pulseMag + pulseMag*sinf(gameTime*pulseFreq);

            char cbuf[48];
            snprintf(cbuf,sizeof(cbuf),"%d STREAK!   x%.1f",combo,comboMult);
            int ctw = MeasureText(cbuf,26);
            Color tcol = barCol; tcol.a=(unsigned char)(pa*255.0f);
            DrawText(cbuf,SW/2-ctw/2+1,67,26,(Color){0,0,0,80});
            DrawText(cbuf,SW/2-ctw/2,  66,26,tcol);

            int barX=SW/2-115, barY=98, barW=230, barH=10;
            DrawRectangle(barX,barY,barW,barH,(Color){30,12,12,200});
            int filled=(int)((float)barW*frac);
            if (filled>0){
                DrawRectangle(barX,barY,filled,barH,barCol);
                int glint=barX+filled-6;
                if (glint>barX)
                    DrawRectangle(glint,barY,5,barH,
                                  (Color){255,255,255,(unsigned char)(55.0f*pa)});
            }
            DrawRectangleLines(barX,barY,barW,barH,(Color){80,80,80,100});
            for (int seg=1;seg<=3;seg++){
                int tx=barX+(int)((float)barW*seg/4.0f);
                DrawRectangle(tx-1,barY,2,barH,(Color){0,0,0,60});
            }
            if (frac<0.25f){
                const char *warn="KEEP GOING!"; int ww=MeasureText(warn,13);
                DrawText(warn,SW/2-ww/2,113,13,
                         (Color){255,80,50,(unsigned char)(pa*215.0f)});
            }
            if (comboMult>=MAX_COMBO_MULT){
                const char *mx="MAX x4!"; int mw=MeasureText(mx,13);
                DrawText(mx,SW/2-mw/2,113,13,
                         (Color){255,220,50,(unsigned char)(pa*230.0f)});
            }
        }

        /* Level banner */
        if (levelBanner > 0.0f){
            float a = fminf(levelBanner,1.0f)*255.0f;
            char lb[24]; snprintf(lb,sizeof(lb),"LEVEL %d!",level);
            int ltw = MeasureText(lb,52);
            DrawText(lb,SW/2-ltw/2+2,SH/2-58,52,(Color){0,0,0,(unsigned char)(a*0.4f)});
            DrawText(lb,SW/2-ltw/2,  SH/2-60,52,(Color){255,230,50,(unsigned char)a});
            const char *sub="Speed increased!"; int ssw=MeasureText(sub,20);
            DrawText(sub,SW/2-ssw/2,SH/2+2,20,(Color){255,200,100,(unsigned char)(a*0.80f)});
        }

        /* FIX-12: red screen hurt flash */
        if (hurtFlash > 0.0f){
            DrawRectangle(0,0,SW,SH,
                (Color){220,30,30,(unsigned char)(hurtFlash*120.0f)});
        }

        if (gameState==GS_PLAYING)
            DrawText("CLICK TO POP  |  P: Pause",
                     SW/2-MeasureText("CLICK TO POP  |  P: Pause",13)/2,
                     SH-17,13,(Color){255,255,255,100});

        /* MENU */
        if (gameState==GS_MENU){
            DrawRectangle(0,0,SW,SH,(Color){0,0,0,182});
            const char *title="BALLOON POPPER"; int ttw=MeasureText(title,58);
            DrawText(title,SW/2-ttw/2+3,88,58,(Color){0,0,0,110});
            DrawText(title,SW/2-ttw/2,  85,58,(Color){255,230,50,255});
            float bob=sinf(menuTime*4.5f)*9.0f;
            DrawCircle(SW/2-80,(int)(215+bob),       28,(Color){220,60,60,255});
            DrawCircle(SW/2-89,(int)(205+bob),       10,(Color){255,200,200,160});
            DrawCircle(SW/2+80,(int)(215-bob),       28,(Color){60,120,220,255});
            DrawCircle(SW/2+71,(int)(205-bob),       10,(Color){180,200,255,160});
            DrawCircle(SW/2,   (int)(200+bob*0.5f),  22,(Color){50,200,80,255});
            DrawCircle(SW/2-7, (int)(191+bob*0.5f),   8,(Color){180,255,200,160});
            const char *items[]={"PLAY!","EXIT"};
            for (int i=0;i<2;i++){
                bool sel=(i==menuOption);
                Color col=sel?(Color){255,230,50,255}:(Color){200,200,200,220};
                int itw=MeasureText(items[i],34);
                if (sel){
                    DrawRectangleRounded(
                        (Rectangle){(float)(SW/2-itw/2-22),(float)(332+i*56-5),(float)(itw+44),44.0f},
                        0.4f,6,(Color){255,230,50,28});
                    DrawText(">",SW/2-itw/2-38,332+i*56,34,col);
                    DrawText("<",SW/2+itw/2+10,332+i*56,34,col);
                }
                DrawText(items[i],SW/2-itw/2,332+i*56,34,col);
            }
            DrawText("Rare balloons are SLOWER - aim carefully!",
                     SW/2-MeasureText("Rare balloons are SLOWER - aim carefully!",14)/2,
                     508,14,(Color){200,230,255,200});
            DrawText("Red flashing = about to escape! Click fast!",
                     SW/2-MeasureText("Red flashing = about to escape! Click fast!",13)/2,
                     528,13,(Color){255,160,160,200});
            DrawText("Every 2 levels = +1 life restored",
                     SW/2-MeasureText("Every 2 levels = +1 life restored",13)/2,
                     548,13,(Color){180,255,180,180});
            if (highScore>0)
                DrawText(TextFormat("Best: %d",highScore),
                         SW/2-42,570,16,(Color){255,220,80,200});
        }

        /* PAUSED */
        if (gameState==GS_PAUSED){
            DrawRectangle(0,0,SW,SH,(Color){0,0,0,155});
            const char *pm="PAUSED";
            DrawText(pm,SW/2-MeasureText(pm,55)/2,SH/2-55,55,WHITE);
            DrawText("Press P to Resume",
                     SW/2-MeasureText("Press P to Resume",22)/2,SH/2+12,22,LIGHTGRAY);
        }

        /* GAME OVER */
        if (gameState==GS_GAMEOVER){
            DrawRectangle(0,0,SW,SH,(Color){0,0,0,192});
            const char *go="GAME OVER"; int gtw=MeasureText(go,62);
            DrawText(go,SW/2-gtw/2+3,168,62,(Color){0,0,0,100});
            DrawText(go,SW/2-gtw/2,  165,62,(Color){220,60,60,255});
            DrawText(TextFormat("SCORE:  %d",  score),
                     SW/2-MeasureText("SCORE:  000000",28)/2,258,28,WHITE);
            DrawText(TextFormat("BEST:   %d",  highScore),
                     SW/2-MeasureText("BEST:   000000",22)/2,296,22,(Color){255,220,80,255});
            DrawText(TextFormat("LEVEL:  %d",  level),
                     SW/2-MeasureText("LEVEL:  0",20)/2,328,20,(Color){180,220,255,220});
            DrawText(TextFormat("POPPED: %d",  balloonsPopped),
                     SW/2-MeasureText("POPPED: 000",20)/2,355,20,(Color){180,220,255,220});
            DrawRectangleRounded(
                (Rectangle){(float)(SW/2-145),402.0f,290.0f,46.0f},
                0.35f,6,(Color){50,200,80,35});
            DrawText("R - Play Again",
                     SW/2-MeasureText("R - Play Again",26)/2,410,26,(Color){80,230,100,255});
            DrawText("ENTER - Main Menu",
                     SW/2-MeasureText("ENTER - Main Menu",18)/2,460,18,LIGHTGRAY);
        }

        EndDrawing();
    }
    CloseWindow();
    return 0;
}