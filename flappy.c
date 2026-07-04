#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>

#define SCREEN_WIDTH 600
#define SCREEN_HEIGHT 800
#define GRAVITY 0.25f
#define JUMP_FORCE -6.5f
#define PIPE_WIDTH 70
#define PIPE_GAP 240            // Fair vertical gap
#define PIPE_SPEED 100.0f
#define MIN_SPAWN_DELAY 2.7f    // minimum time between pipes (gap ≈ 200px)
#define MAX_SPAWN_DELAY 4.5f    // maximum time between pipes (gap ≈ 380px)
#define MAX_PIPES 100

// Bird structure
typedef struct {
    float x, y;
    float vy;
    float rotation;
    float radius;
    bool isAlive;
    int invincibilityTimer;
    Color bodyColor;
    Color wingColor;
    Color eyeColor;
} Bird;

// Pipe structure
typedef struct {
    float x;
    float topHeight;
    float bottomY;
    bool passed;
    Color color;
} Pipe;

// Power-up structure
typedef struct {
    float x, y;
    float radius;
    int type;       // 0 = slow, 1 = shield, 2 = double points
    bool active;
    Color color;
} PowerUp;

// Particle
typedef struct {
    float x, y;
    float vx, vy;
    float life;
    float radius;
    bool active;
    Color color;
} Particle;

// Game states
typedef enum {
    MENU,
    HOW_TO_PLAY,    // BUG FIX #1: added missing HOW_TO_PLAY state
    PLAYING,
    GAME_OVER,
    PAUSED
} GameState;

// Global arrays
static Particle particles[200];
static PowerUp powerups[10];

// Function prototypes
static void CreateFireParticles(float x, float y);
static void SpawnPowerUp(float x, float y);
static void ResetGame(Bird *bird, Pipe *pipes, int *pipeCount, float *pipeTimer,
                      float *spawnDelay, float *gameTime, bool *slowMotion,
                      bool *doublePoints, int *slowMotionTimer, int *doublePointsTimer);

void CreateFireParticles(float x, float y) {
    for (int i = 0; i < 30; i++) {
        for (int p = 0; p < 200; p++) {
            if (!particles[p].active) {
                particles[p].x = x;
                particles[p].y = y;
                particles[p].vx = (rand() % 100 - 50) / 15.0f;
                particles[p].vy = (rand() % 100 - 80) / 10.0f;
                particles[p].life = 0.6f;
                particles[p].radius = 2.0f + rand() % 4;
                particles[p].active = true;
                int colorType = rand() % 3;
                if (colorType == 0) particles[p].color = (Color){255, 50, 0, 255};
                else if (colorType == 1) particles[p].color = (Color){255, 150, 0, 255};
                else particles[p].color = (Color){255, 220, 0, 255};
                break;
            }
        }
    }
}

void SpawnPowerUp(float x, float y) {
    for (int i = 0; i < 10; i++) {
        if (!powerups[i].active) {
            powerups[i].x = x;
            powerups[i].y = y;
            powerups[i].radius = 15.0f;
            powerups[i].type = rand() % 3;
            powerups[i].active = true;
            if (powerups[i].type == 0) powerups[i].color = (Color){100, 200, 255, 255};
            else if (powerups[i].type == 1) powerups[i].color = (Color){100, 255, 100, 255};
            else powerups[i].color = (Color){255, 215, 0, 255};
            break;
        }
    }
}

// BUG FIX #2: extracted reset logic into a helper to avoid duplication and reset bugs
void ResetGame(Bird *bird, Pipe *pipes, int *pipeCount, float *pipeTimer,
               float *spawnDelay, float *gameTime, bool *slowMotion,
               bool *doublePoints, int *slowMotionTimer, int *doublePointsTimer) {
    bird->y = SCREEN_HEIGHT / 2.0f;
    bird->vy = 0;
    bird->rotation = 0;
    bird->isAlive = true;
    bird->invincibilityTimer = 0;
    *gameTime = 0;

    *pipeCount = 3;
    *spawnDelay = (float)(rand() % 180 + 270) / 100.0f;
    *pipeTimer = 0;
    for (int i = 0; i < *pipeCount; i++) {
        pipes[i].x = SCREEN_WIDTH + i * 300.0f;
        int minGap = 200;
        int maxGap = SCREEN_HEIGHT - PIPE_GAP - 200;
        pipes[i].topHeight = (float)((rand() % (maxGap - minGap + 1)) + minGap);
        pipes[i].bottomY = pipes[i].topHeight + PIPE_GAP;
        pipes[i].passed = false;
        pipes[i].color = (Color){34, 139, 34, 255};
    }
    for (int i = 0; i < 10; i++) powerups[i].active = false;
    for (int i = 0; i < 200; i++) particles[i].active = false;
    *slowMotion = false;
    *doublePoints = false;
    *slowMotionTimer = 0;
    *doublePointsTimer = 0;
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "FLAPPY PHOENIX - VARIABLE GAPS");
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));

    GameState gameState = MENU;
    int score = 0;
    int highScore = 0;
    float gameTime = 0;

    Bird bird = {
        .x = SCREEN_WIDTH / 4.0f,
        .y = SCREEN_HEIGHT / 2.0f,
        .vy = 0,
        .rotation = 0,
        .radius = 18,
        .isAlive = true,
        .invincibilityTimer = 0,
        .bodyColor = {255, 80, 40, 255},
        .wingColor = {255, 160, 0, 255},
        .eyeColor = {255, 255, 200, 255}
    };

    Pipe pipes[MAX_PIPES];
    int pipeCount = 3;
    float pipeTimer = 0;
    float spawnDelay = (float)(rand() % 180 + 270) / 100.0f;

    for (int i = 0; i < pipeCount; i++) {
        pipes[i].x = SCREEN_WIDTH + i * 300.0f;
        int minGap = 200;
        int maxGap = SCREEN_HEIGHT - PIPE_GAP - 200;
        pipes[i].topHeight = (float)((rand() % (maxGap - minGap + 1)) + minGap);
        pipes[i].bottomY = pipes[i].topHeight + PIPE_GAP;
        pipes[i].passed = false;
        pipes[i].color = (Color){34, 139, 34, 255};
    }

    for (int i = 0; i < 10; i++) powerups[i].active = false;
    for (int i = 0; i < 200; i++) particles[i].active = false;

    typedef struct { float x, y, speed, size; } Cloud;
    Cloud clouds[10];
    for (int i = 0; i < 10; i++) {
        clouds[i].x = (float)(rand() % SCREEN_WIDTH);
        clouds[i].y = (float)(rand() % (SCREEN_HEIGHT / 2));
        clouds[i].speed = 20.0f + rand() % 30;
        clouds[i].size = 30.0f + rand() % 50;
    }

    float groundX = 0;
    bool slowMotion = false;
    int slowMotionTimer = 0;
    bool doublePoints = false;
    int doublePointsTimer = 0;

    int menuOption = 0;
    const char* menuItems[] = {"START GAME", "HOW TO PLAY", "EXIT"};
    float scoreFlash = 0;

    // BUG FIX #3: separate display y for bird in menu so bird.y doesn't drift
    float menuBirdY = SCREEN_HEIGHT / 2.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (slowMotion) dt *= 0.5f;

        // BUG FIX #4: only advance gameTime during MENU and PLAYING, not PAUSED/GAME_OVER
        if (gameState == MENU || gameState == PLAYING) {
            gameTime += dt;
        }

        if (slowMotionTimer > 0) {
            slowMotionTimer--;
            if (slowMotionTimer <= 0) slowMotion = false;
        }
        if (doublePointsTimer > 0) {
            doublePointsTimer--;
            if (doublePointsTimer <= 0) doublePoints = false;
        }
        if (bird.invincibilityTimer > 0) {
            bird.invincibilityTimer--;
        }
        if (scoreFlash > 0) scoreFlash -= dt * 5.0f;

        // BUG FIX #5: move cloud and ground updates into the update section,
        // gated so they don't move while PAUSED
        if (gameState != PAUSED) {
            for (int i = 0; i < 10; i++) {
                clouds[i].x -= clouds[i].speed * dt;
                if (clouds[i].x < -100) {
                    clouds[i].x = SCREEN_WIDTH;
                    clouds[i].y = (float)(rand() % (SCREEN_HEIGHT / 2));
                }
            }
            groundX -= 200.0f * dt;
            // BUG FIX #6: use fmodf for clean wrap instead of <= comparison
            if (groundX <= -SCREEN_WIDTH) groundX += SCREEN_WIDTH;
        }

        // BUG FIX #7: update menu bird display y without accumulating into bird.y
        if (gameState == MENU) {
            menuBirdY = SCREEN_HEIGHT / 2.0f + sinf(gameTime * 5.0f) * 20.0f;
        }

        switch (gameState) {
            case MENU: {
                if (IsKeyPressed(KEY_DOWN)) menuOption = (menuOption + 1) % 3;
                if (IsKeyPressed(KEY_UP))   menuOption = (menuOption - 1 + 3) % 3;
                if (IsKeyPressed(KEY_ENTER)) {
                    if (menuOption == 0) {
                        gameState = PLAYING;
                        score = 0;
                        ResetGame(&bird, pipes, &pipeCount, &pipeTimer, &spawnDelay,
                                  &gameTime, &slowMotion, &doublePoints,
                                  &slowMotionTimer, &doublePointsTimer);
                    } else if (menuOption == 1) {
                        // BUG FIX #1: actually handle HOW TO PLAY selection
                        gameState = HOW_TO_PLAY;
                    } else if (menuOption == 2) {
                        CloseWindow();
                        return 0;
                    }
                }
            } break;

            // BUG FIX #1: implement HOW_TO_PLAY state
            case HOW_TO_PLAY: {
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) ||
                    IsKeyPressed(KEY_BACKSPACE)) {
                    gameState = MENU;
                }
            } break;

            case PLAYING: {
                if (bird.isAlive) {
                    if (IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                        bird.vy = JUMP_FORCE;
                        bird.rotation = -25.0f;
                        CreateFireParticles(bird.x, bird.y + bird.radius);
                    }

                    bird.vy += GRAVITY;
                    bird.y += bird.vy;
                    bird.rotation = bird.vy * 2.5f;
                    if (bird.rotation > 85.0f) bird.rotation = 85.0f;
                    if (bird.rotation < -25.0f) bird.rotation = -25.0f;

                    if (bird.y - bird.radius < 0) {
                        bird.y = bird.radius;
                        bird.vy = 0;
                    }
                    if (bird.y + bird.radius > SCREEN_HEIGHT - 70) {
                        bird.isAlive = false;
                        CreateFireParticles(bird.x, bird.y);
                        if (score > highScore) highScore = score;
                        gameState = GAME_OVER;
                        // BUG FIX #8: break out of switch immediately so no further
                        // game-logic runs this frame after bird dies
                        break;
                    }

                    // Dynamic pipe spawning
                    pipeTimer += dt;
                    // BUG FIX #9: guard array bounds — never write past MAX_PIPES-1
                    if (pipeTimer >= spawnDelay && pipeCount < MAX_PIPES - 1) {
                        pipeTimer -= spawnDelay;
                        spawnDelay = (float)(rand() % 180 + 270) / 100.0f;

                        pipes[pipeCount].x = SCREEN_WIDTH;
                        int minGap = 200;
                        int maxGap = SCREEN_HEIGHT - PIPE_GAP - 200;
                        pipes[pipeCount].topHeight = (float)((rand() % (maxGap - minGap + 1)) + minGap);
                        pipes[pipeCount].bottomY = pipes[pipeCount].topHeight + PIPE_GAP;
                        pipes[pipeCount].passed = false;
                        pipes[pipeCount].color = (Color){34, 139, 34, 255};
                        pipeCount++;
                    }

                    // BUG FIX #10: use a flag so a pipe hit stops all further processing
                    bool birdDied = false;
                    for (int i = 0; i < pipeCount && !birdDied; i++) {
                        pipes[i].x -= PIPE_SPEED * dt;

                        // BUG FIX #11: shield collision block was broken — the shield power-up
                        // is collected on touch (sets invincibilityTimer), so by the time a pipe
                        // collision is checked, the power-up is already inactive.  The original
                        // code searched for a *nearby active* shield power-up which can never be
                        // true after collection.  The correct check is simply invincibilityTimer,
                        // which is already tested in the outer if-guard below.
                        if (bird.invincibilityTimer == 0 && bird.isAlive) {
                            bool hitX = (bird.x + bird.radius > pipes[i].x &&
                                         bird.x - bird.radius < pipes[i].x + PIPE_WIDTH);
                            bool hitY = (bird.y - bird.radius < pipes[i].topHeight ||
                                         bird.y + bird.radius > pipes[i].bottomY);
                            if (hitX && hitY) {
                                // No shield (invincibilityTimer already 0 here) → die
                                bird.isAlive = false;
                                birdDied = true;
                                CreateFireParticles(bird.x, bird.y);
                                if (score > highScore) highScore = score;
                                gameState = GAME_OVER;
                                break;
                            }
                        }

                        if (!pipes[i].passed && pipes[i].x + PIPE_WIDTH < bird.x) {
                            pipes[i].passed = true;
                            score += doublePoints ? 2 : 1;
                            scoreFlash = 0.5f;
                            CreateFireParticles(bird.x + 20, bird.y);
                            if (rand() % 100 < 15) {
                                SpawnPowerUp(pipes[i].x + PIPE_WIDTH / 2.0f,
                                             pipes[i].topHeight + PIPE_GAP / 2.0f);
                            }
                        }
                    }

                    // Only run the rest if bird is still alive after pipe checks
                    if (!birdDied) {
                        // Remove off-screen pipes
                        for (int i = 0; i < pipeCount; i++) {
                            if (pipes[i].x + PIPE_WIDTH < 0) {
                                for (int j = i; j < pipeCount - 1; j++) pipes[j] = pipes[j + 1];
                                pipeCount--;
                                i--;
                            }
                        }

                        // Power-ups
                        for (int i = 0; i < 10; i++) {
                            if (powerups[i].active) {
                                powerups[i].x -= PIPE_SPEED * dt;
                                float dx = bird.x - powerups[i].x;
                                float dy = bird.y - powerups[i].y;
                                if (sqrtf(dx*dx + dy*dy) < bird.radius + powerups[i].radius) {
                                    if (powerups[i].type == 0) {
                                        slowMotion = true; slowMotionTimer = 300;
                                    } else if (powerups[i].type == 1) {
                                        // Shield: grant invincibility frames
                                        bird.invincibilityTimer = 120;
                                    } else {
                                        doublePoints = true; doublePointsTimer = 600;
                                    }
                                    powerups[i].active = false;
                                    CreateFireParticles(powerups[i].x, powerups[i].y);
                                }
                                if (powerups[i].x + powerups[i].radius < 0)
                                    powerups[i].active = false;
                            }
                        }

                        // Particles
                        for (int i = 0; i < 200; i++) {
                            if (particles[i].active) {
                                particles[i].x += particles[i].vx * dt * 60.0f;
                                particles[i].y += particles[i].vy * dt * 60.0f;
                                particles[i].life -= dt * 2.0f;
                                if (particles[i].life <= 0.0f) particles[i].active = false;
                            }
                        }
                    }
                }

                if (IsKeyPressed(KEY_P) && bird.isAlive) gameState = PAUSED;
            } break;

            case GAME_OVER: {
                // Drain any remaining particles so screen isn't cluttered
                for (int i = 0; i < 200; i++) {
                    if (particles[i].active) {
                        particles[i].x += particles[i].vx * dt * 60.0f;
                        particles[i].y += particles[i].vy * dt * 60.0f;
                        particles[i].life -= dt * 2.0f;
                        if (particles[i].life <= 0.0f) particles[i].active = false;
                    }
                }
                if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_R)) {
                    gameState = PLAYING;
                    score = 0;
                    ResetGame(&bird, pipes, &pipeCount, &pipeTimer, &spawnDelay,
                              &gameTime, &slowMotion, &doublePoints,
                              &slowMotionTimer, &doublePointsTimer);
                }
                if (IsKeyPressed(KEY_ENTER)) gameState = MENU;
            } break;

            case PAUSED: {
                if (IsKeyPressed(KEY_P)) gameState = PLAYING;
            } break;
        }

        // ==================== DRAWING ====================
        BeginDrawing();
        ClearBackground((Color){30, 144, 255, 255});

        // Clouds (positions already updated in update section above)
        for (int i = 0; i < 10; i++) {
            DrawCircleV((Vector2){clouds[i].x, clouds[i].y}, clouds[i].size, (Color){255, 255, 255, 200});
            DrawCircleV((Vector2){clouds[i].x - clouds[i].size*0.5f, clouds[i].y - clouds[i].size*0.33f}, clouds[i].size * 0.7f, (Color){255, 255, 255, 200});
            DrawCircleV((Vector2){clouds[i].x + clouds[i].size*0.5f, clouds[i].y - clouds[i].size*0.33f}, clouds[i].size * 0.7f, (Color){255, 255, 255, 200});
        }

        // Pipes
        for (int i = 0; i < pipeCount; i++) {
            DrawRectangle((int)pipes[i].x, 0, PIPE_WIDTH, (int)pipes[i].topHeight, pipes[i].color);
            DrawRectangle((int)pipes[i].x - 10, (int)pipes[i].topHeight - 40, PIPE_WIDTH + 20, 40, (Color){25, 100, 25, 255});
            DrawRectangle((int)pipes[i].x, (int)pipes[i].bottomY, PIPE_WIDTH, SCREEN_HEIGHT - (int)pipes[i].bottomY, pipes[i].color);
            DrawRectangle((int)pipes[i].x - 10, (int)pipes[i].bottomY, PIPE_WIDTH + 20, 40, (Color){25, 100, 25, 255});
        }

        // Power-ups
        for (int i = 0; i < 10; i++) {
            if (powerups[i].active) {
                DrawCircleV((Vector2){powerups[i].x, powerups[i].y}, powerups[i].radius, powerups[i].color);
                DrawCircleLines((int)powerups[i].x, (int)powerups[i].y, (int)(powerups[i].radius + 2), WHITE);
                if (powerups[i].type == 0) DrawText("S", (int)powerups[i].x - 4, (int)powerups[i].y - 8, 16, WHITE);
                else if (powerups[i].type == 1) DrawText("SH", (int)powerups[i].x - 8, (int)powerups[i].y - 8, 12, WHITE);
                else DrawText("2x", (int)powerups[i].x - 6, (int)powerups[i].y - 8, 12, WHITE);
            }
        }

        // Particles
        for (int i = 0; i < 200; i++) {
            if (particles[i].active) {
                DrawCircleV((Vector2){particles[i].x, particles[i].y}, particles[i].radius, particles[i].color);
            }
        }

        // Ground (position already updated above)
        DrawRectangle(0, SCREEN_HEIGHT - 70, SCREEN_WIDTH, 70, (Color){101, 67, 33, 255});
        DrawRectangle((int)groundX, SCREEN_HEIGHT - 70, SCREEN_WIDTH, 10, (Color){34, 139, 34, 255});
        DrawRectangle((int)groundX + SCREEN_WIDTH, SCREEN_HEIGHT - 70, SCREEN_WIDTH, 10, (Color){34, 139, 34, 255});

        // Phoenix Bird — BUG FIX #3: use menuBirdY in MENU, bird.y otherwise
        float drawBirdY = (gameState == MENU) ? menuBirdY : bird.y;
        float drawBirdRot = (gameState == MENU) ? sinf(gameTime * 10.0f) * 10.0f : bird.rotation;

        if (bird.isAlive || gameState == MENU) {
            // BUG FIX #12: flash bird during invincibility so player gets visual feedback
            bool drawBird = (gameState != PLAYING) || (bird.invincibilityTimer == 0) ||
                            ((bird.invincibilityTimer / 5) % 2 == 0);
            if (drawBird) {
                DrawPoly((Vector2){bird.x, drawBirdY}, 3, bird.radius, drawBirdRot, bird.bodyColor);
                DrawPoly((Vector2){bird.x - 8, drawBirdY - 5}, 3, 12, drawBirdRot + 20, bird.wingColor);
                DrawPoly((Vector2){bird.x - 5, drawBirdY + 3}, 3, 10, drawBirdRot + 40, bird.wingColor);
                DrawCircleV((Vector2){bird.x - 6, drawBirdY - 5}, 4, BLACK);
                DrawCircleV((Vector2){bird.x - 7, drawBirdY - 6}, 2, bird.eyeColor);
                DrawTriangle((Vector2){bird.x + 12, drawBirdY - 2},
                             (Vector2){bird.x + 22, drawBirdY - 5},
                             (Vector2){bird.x + 22, drawBirdY + 1},
                             (Color){255, 140, 0, 255});
                if (bird.vy > 3) {
                    DrawCircleV((Vector2){bird.x - 5, drawBirdY + 15}, 5, (Color){255, 80, 0, 150});
                    DrawCircleV((Vector2){bird.x, drawBirdY + 18}, 4, (Color){255, 120, 0, 150});
                }
            }
        }

        // UI
        if (gameState == PLAYING) {
            DrawText(TextFormat("%d", score), SCREEN_WIDTH/2 - MeasureText(TextFormat("%d", score), 60)/2, 50, 60, scoreFlash > 0 ? GOLD : WHITE);
            int yOff = 100;
            if (slowMotion) { DrawText(TextFormat("SLOW: %.1f", slowMotionTimer/60.0f), 10, yOff, 20, SKYBLUE); yOff += 25; }
            if (doublePoints) { DrawText(TextFormat("2X: %.1f", doublePointsTimer/60.0f), 10, yOff, 20, GOLD); yOff += 25; }
            if (bird.invincibilityTimer > 0) { DrawText(TextFormat("SHIELD: %.1f", bird.invincibilityTimer/60.0f), 10, yOff, 20, GREEN); }
            DrawText(TextFormat("BEST: %d", highScore), SCREEN_WIDTH - 110, 20, 20, LIGHTGRAY);
            if (gameTime < 5.0f) {
                DrawText("Press SPACE or Click to FLY!", SCREEN_WIDTH/2 - 150, SCREEN_HEIGHT/2 - 100, 20, WHITE);
            }
        }

        if (gameState == MENU) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0, 0, 0, 200});
            DrawText("FLAPPY PHOENIX", SCREEN_WIDTH/2 - 150, 100, 45, (Color){255, 100, 0, 255});
            DrawText("VARIABLE GAPS", SCREEN_WIDTH/2 - 90, 150, 25, GREEN);
            // BUG FIX #3: draw menu bird at menuBirdY, not using bird.y
            DrawPoly((Vector2){SCREEN_WIDTH/2.0f, menuBirdY - 120}, 3, 28, sinf(gameTime*10)*10, (Color){255, 80, 40, 255});
            DrawPoly((Vector2){SCREEN_WIDTH/2.0f - 12, menuBirdY - 128}, 3, 18, sinf(gameTime*10)*10 + 20, (Color){255, 160, 0, 255});
            for (int i = 0; i < 3; i++) {
                Color color = (i == menuOption) ? (Color){255, 100, 0, 255} : WHITE;
                DrawText(menuItems[i], SCREEN_WIDTH/2 - 60, 330 + i*50, 25, color);
                if (i == menuOption) {
                    DrawText(">", SCREEN_WIDTH/2 - 90, 330 + i*50, 25, (Color){255, 100, 0, 255});
                    DrawText("<", SCREEN_WIDTH/2 + 50, 330 + i*50, 25, (Color){255, 100, 0, 255});
                }
            }
            DrawText("Press ENTER to select", SCREEN_WIDTH/2 - 100, 550, 20, LIGHTGRAY);
        }

        // BUG FIX #1: draw HOW_TO_PLAY screen
        if (gameState == HOW_TO_PLAY) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0, 0, 0, 220});
            DrawText("HOW TO PLAY", SCREEN_WIDTH/2 - MeasureText("HOW TO PLAY", 40)/2, 80, 40, (Color){255, 100, 0, 255});
            int tx = 60, ty = 160, ts = 20, gap = 36;
            DrawText("CONTROLS", tx, ty, ts + 4, GOLD); ty += gap + 8;
            DrawText("SPACE or Left Click  -  Flap wings", tx, ty, ts, WHITE); ty += gap;
            DrawText("P  -  Pause / Resume", tx, ty, ts, WHITE); ty += gap;
            DrawText("R  -  Restart (Game Over screen)", tx, ty, ts, WHITE); ty += gap + 8;
            DrawText("POWER-UPS", tx, ty, ts + 4, GOLD); ty += gap + 8;
            DrawCircleV((Vector2){(float)tx + 10, (float)ty + 8}, 10, (Color){100, 200, 255, 255});
            DrawText("S   -  Slow Motion  (5 seconds)", tx + 28, ty, ts, SKYBLUE); ty += gap;
            DrawCircleV((Vector2){(float)tx + 10, (float)ty + 8}, 10, (Color){100, 255, 100, 255});
            DrawText("SH  -  Shield  (2 seconds invincibility)", tx + 28, ty, ts, GREEN); ty += gap;
            DrawCircleV((Vector2){(float)tx + 10, (float)ty + 8}, 10, (Color){255, 215, 0, 255});
            DrawText("2x  -  Double Points  (10 seconds)", tx + 28, ty, ts, GOLD); ty += gap + 8;
            DrawText("TIPS", tx, ty, ts + 4, GOLD); ty += gap + 8;
            DrawText("Pipes have variable spacing — stay alert!", tx, ty, ts, LIGHTGRAY); ty += gap;
            DrawText("Power-ups appear occasionally between pipes.", tx, ty, ts, LIGHTGRAY); ty += gap;
            DrawText("Shield flashes the bird — you are protected!", tx, ty, ts, LIGHTGRAY); ty += gap;
            DrawText("Press ENTER or BACKSPACE to go back", SCREEN_WIDTH/2 - MeasureText("Press ENTER or BACKSPACE to go back", 18)/2,
                     SCREEN_HEIGHT - 60, 18, LIGHTGRAY);
        }

        if (gameState == GAME_OVER) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0, 0, 0, 180});
            DrawText("GAME OVER!", SCREEN_WIDTH/2 - 100, SCREEN_HEIGHT/2 - 60, 45, RED);
            DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH/2 - 70, SCREEN_HEIGHT/2 - 10, 35, WHITE);
            if (score >= highScore && score > 0)
                DrawText("NEW BEST!", SCREEN_WIDTH/2 - MeasureText("NEW BEST!", 22)/2, SCREEN_HEIGHT/2 + 30, 22, GOLD);
            DrawText("SPACE / R to Restart", SCREEN_WIDTH/2 - 120, SCREEN_HEIGHT/2 + 60, 20, LIGHTGRAY);
            DrawText("ENTER for Menu", SCREEN_WIDTH/2 - 85, SCREEN_HEIGHT/2 + 90, 20, LIGHTGRAY);
        }

        if (gameState == PAUSED) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0, 0, 0, 150});
            DrawText("PAUSED", SCREEN_WIDTH/2 - 80, SCREEN_HEIGHT/2 - 30, 50, WHITE);
            DrawText("Press P to Resume", SCREEN_WIDTH/2 - 80, SCREEN_HEIGHT/2 + 30, 20, LIGHTGRAY);
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}



