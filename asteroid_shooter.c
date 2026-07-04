#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <time.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define MAX_ASTEROIDS 30
#define MAX_BULLETS 50
#define MAX_PARTICLES 200
#define MAX_POWERUPS 10

// BUG FIX #13: helper macros for int min/max to avoid fmin/fmax on integers
#define IMIN(a, b) ((a) < (b) ? (a) : (b))
#define IMAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct {
    float x, y;
    float width, height;
    int lives;
    int maxLives;
    int invincibilityTimer;
    bool isInvincible;
    Color color;
    float hitFlash;
    bool hasRapidFire;
    float rapidFireTimer;
    bool hasShield;
    float shieldHealth;
    float shieldTimer;
    bool hasHoming;
    float homingTimer;
    float shootCooldown;
    int weaponLevel;
} Player;

typedef struct {
    float x, y;
    float radius;
    float vx, vy;
    float rotation;
    float rotationSpeed;
    bool active;
    int type;   // 0=normal, 1=fast, 2=healthy, 3=splitting
    int size;   // 0=large, 1=medium, 2=small
    int health;
    Color color;
} Asteroid;

typedef struct {
    float x, y;
    float vx, vy;
    float radius;
    bool active;
    int life;
    bool isHoming;
    int targetIndex;
    Color color;
} Bullet;

typedef struct {
    float x, y;
    float radius;
    int type;   // 0=rapid fire, 1=shield, 2=homing, 3=health, 4=weapon upgrade
    bool active;
    float life;
    Color color;
} PowerUp;

typedef struct {
    float x, y;
    float vx, vy;
    float life;
    float radius;
    bool active;
    Color color;
} Particle;

typedef struct {
    float x, y;
    float radius;
    float vx, vy;
    int health;
    int maxHealth;
    bool active;
    float attackCooldown;
    int phase;
    Color color;
} Boss;

typedef enum {
    MENU,
    HOW_TO_PLAY,    // BUG FIX #7: added missing state
    PLAYING,
    GAME_OVER,
    PAUSED,
    BOSS_FIGHT
} GameState;

// -----------------------------------------------------------------------
// Helper functions (all at file scope — BUG FIX #1: no nested functions)
// -----------------------------------------------------------------------

void CreateExplosion(float x, float y, Color color, Particle particles[], int maxParticles) {
    // Spawn several particles per call for a visible burst
    for (int count = 0; count < 8; count++) {
        for (int i = 0; i < maxParticles; i++) {
            if (!particles[i].active) {
                particles[i].x = x;
                particles[i].y = y;
                particles[i].vx = (rand() % 200 - 100) / 15.0f;
                particles[i].vy = (rand() % 200 - 100) / 15.0f;
                particles[i].life = 0.8f + (rand() % 100) / 100.0f;
                particles[i].radius = 2 + rand() % 6;
                particles[i].active = true;
                particles[i].color = color;
                break;
            }
        }
    }
}

void SpawnAsteroid(int type, int size, float x, float y, Asteroid asteroids[], int maxAsteroids) {
    for (int i = 0; i < maxAsteroids; i++) {
        if (!asteroids[i].active) {
            asteroids[i].active = true;
            asteroids[i].type = type;
            asteroids[i].size = size;

            if (type == 0) {        // Normal
                asteroids[i].radius = (size == 0) ? 30 : (size == 1) ? 20 : 12;
                asteroids[i].health = (size == 0) ? 3 : (size == 1) ? 2 : 1;
                asteroids[i].color = (Color){100 + rand()%50, 70 + rand()%30, 50 + rand()%30, 255};
                asteroids[i].vx = (rand() % 200 - 100) / 60.0f;
                asteroids[i].vy = (rand() % 200 - 100) / 60.0f;
            } else if (type == 1) { // Fast
                asteroids[i].radius = (size == 0) ? 25 : (size == 1) ? 15 : 10;
                asteroids[i].health = (size == 0) ? 2 : 1;
                asteroids[i].color = (Color){150, 100, 200, 255};
                asteroids[i].vx = (rand() % 400 - 200) / 40.0f;
                asteroids[i].vy = (rand() % 400 - 200) / 40.0f;
            } else if (type == 2) { // Healthy
                asteroids[i].radius = (size == 0) ? 35 : (size == 1) ? 25 : 15;
                asteroids[i].health = (size == 0) ? 6 : (size == 1) ? 4 : 2;
                asteroids[i].color = (Color){50, 150, 50, 255};
                asteroids[i].vx = (rand() % 150 - 75) / 80.0f;
                asteroids[i].vy = (rand() % 150 - 75) / 80.0f;
            } else {                // Splitting
                asteroids[i].radius = (size == 0) ? 28 : (size == 1) ? 18 : 10;
                asteroids[i].health = (size == 0) ? 3 : (size == 1) ? 2 : 1;
                asteroids[i].color = (Color){200, 100, 50, 255};
                asteroids[i].vx = (rand() % 200 - 100) / 50.0f;
                asteroids[i].vy = (rand() % 200 - 100) / 50.0f;
            }

            asteroids[i].x = x;
            asteroids[i].y = y;
            asteroids[i].rotation = (float)(rand() % 360);
            asteroids[i].rotationSpeed = (rand() % 200 - 100) / 30.0f;
            break;
        }
    }
}

// BUG FIX #1: SpawnWave moved to file scope with proper parameters
void SpawnWave(int waveNum, Asteroid asteroids[], int maxAsteroids) {
    int asteroidCount = 3 + (waveNum / 2);
    if (asteroidCount > maxAsteroids) asteroidCount = maxAsteroids;
    for (int i = 0; i < asteroidCount; i++) {
        int type = rand() % 4;
        float x = (float)(rand() % (SCREEN_WIDTH - 200) + 100);
        float y = (float)(rand() % (SCREEN_HEIGHT / 3));       // top third only
        SpawnAsteroid(type, 0, x, y, asteroids, maxAsteroids);
    }
}

void SpawnBoss(Boss *boss, int wave) {
    boss->active = true;
    boss->x = SCREEN_WIDTH / 2.0f;
    boss->y = 100;
    boss->radius = 50;
    boss->maxHealth = 50 + wave * 10;
    boss->health = boss->maxHealth;
    boss->vx = 2;
    boss->vy = 0;
    boss->attackCooldown = 0;
    boss->phase = 1;
    boss->color = (Color){150, 50, 200, 255};
}

// BUG FIX #8: consolidated full reset helper so both GAME_OVER→R and MENU→START are identical
void FullReset(Player *player, Asteroid asteroids[], Bullet bullets[],
               Particle particles[], PowerUp powerups[], Boss *boss,
               int *score, int *wave, int *asteroidsDestroyed) {
    *score = 0;
    *wave = 1;
    *asteroidsDestroyed = 0;

    // Full player reset
    player->x = SCREEN_WIDTH / 2.0f;
    player->y = SCREEN_HEIGHT - 100;
    player->lives = 3;
    player->weaponLevel = 1;
    player->hasRapidFire = false;
    player->rapidFireTimer = 0;
    player->hasShield = false;
    player->shieldHealth = 0;
    player->shieldTimer = 0;
    player->hasHoming = false;
    player->homingTimer = 0;
    player->shootCooldown = 0;
    player->isInvincible = false;
    player->invincibilityTimer = 0;
    player->hitFlash = 0;

    for (int i = 0; i < MAX_ASTEROIDS; i++) asteroids[i].active = false;
    for (int i = 0; i < MAX_BULLETS;   i++) bullets[i].active   = false;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
    for (int i = 0; i < MAX_POWERUPS;  i++) powerups[i].active  = false;
    boss->active = false;

    SpawnWave(1, asteroids, MAX_ASTEROIDS);
}

// -----------------------------------------------------------------------
int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "ASTEROID SHOOTER - DELUXE EDITION");
    SetTargetFPS(60);
    InitAudioDevice();
    srand((unsigned int)time(NULL));

    GameState gameState = MENU;
    int score = 0;
    int highScore = 0;
    int wave = 1;
    int asteroidsDestroyed = 0;
    float gameTime = 0;

    Player player = {
        .x = SCREEN_WIDTH / 2.0f,
        .y = SCREEN_HEIGHT - 100,
        .width = 40, .height = 40,
        .lives = 3, .maxLives = 5,
        .invincibilityTimer = 0, .isInvincible = false,
        .color = SKYBLUE, .hitFlash = 0,
        .hasRapidFire = false, .rapidFireTimer = 0,
        .hasShield = false, .shieldHealth = 0, .shieldTimer = 0,
        .hasHoming = false, .homingTimer = 0,
        .shootCooldown = 0, .weaponLevel = 1
    };

    Asteroid asteroids[MAX_ASTEROIDS];
    Bullet bullets[MAX_BULLETS];
    Particle particles[MAX_PARTICLES];
    PowerUp powerups[MAX_POWERUPS];
    Boss boss = {0};

    for (int i = 0; i < MAX_ASTEROIDS; i++) asteroids[i].active = false;
    for (int i = 0; i < MAX_BULLETS;   i++) bullets[i].active   = false;
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].active = false;
    for (int i = 0; i < MAX_POWERUPS;  i++) powerups[i].active  = false;

    // Stars
    typedef struct { float x, y, speed, size; } Star;
    Star stars[200];
    for (int i = 0; i < 200; i++) {
        stars[i].x = (float)(rand() % SCREEN_WIDTH);
        stars[i].y = (float)(rand() % SCREEN_HEIGHT);
        stars[i].speed = 20.0f + rand() % 60;   // px/s so dt-based scroll is smooth
        stars[i].size = 1 + rand() % 3;
    }

    int menuOption = 0;
    const char* menuItems[] = {"START GAME", "HOW TO PLAY", "EXIT"};

    float cameraShake = 0;
    Vector2 cameraOffset = {0, 0};

    // -----------------------------------------------------------------------
    // Main loop
    // -----------------------------------------------------------------------
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        gameTime += dt;

        // Camera shake (update section, not draw)
        if (cameraShake > 0) {
            cameraShake -= dt * 8.0f;
            if (cameraShake < 0) cameraShake = 0;
            // BUG FIX #10: clamp shake offset to ±10px so ship never leaves screen
            float maxOff = 10.0f;
            cameraOffset.x = fmaxf(-maxOff, fminf(maxOff, (float)(rand() % 20 - 10) * cameraShake * 0.3f));
            cameraOffset.y = fmaxf(-maxOff, fminf(maxOff, (float)(rand() % 20 - 10) * cameraShake * 0.3f));
        } else {
            cameraOffset.x = 0;
            cameraOffset.y = 0;
        }

        if (player.hitFlash > 0) player.hitFlash -= dt * 5.0f;

        // Power-up timers
        if (player.hasRapidFire) { player.rapidFireTimer -= dt; if (player.rapidFireTimer <= 0) player.hasRapidFire = false; }
        if (player.hasShield)    { player.shieldTimer    -= dt; if (player.shieldTimer    <= 0) player.hasShield    = false; }
        if (player.hasHoming)    { player.homingTimer    -= dt; if (player.homingTimer    <= 0) player.hasHoming    = false; }

        // BUG FIX #2: update stars[i].x in the update section so wrap persists across frames
        if (gameState == PLAYING || gameState == BOSS_FIGHT) {
            for (int i = 0; i < 200; i++) {
                stars[i].x -= stars[i].speed * dt;
                if (stars[i].x < 0) stars[i].x += SCREEN_WIDTH;
            }
        }

        // -----------------------------------------------------------------------
        switch (gameState) {
            // -------------------------------------------------------------------
            case MENU:
                if (IsKeyPressed(KEY_DOWN)) menuOption = (menuOption + 1) % 3;
                if (IsKeyPressed(KEY_UP))   menuOption = (menuOption - 1 + 3) % 3;
                if (IsKeyPressed(KEY_ENTER)) {
                    if (menuOption == 0) {
                        gameState = PLAYING;
                        FullReset(&player, asteroids, bullets, particles, powerups,
                                  &boss, &score, &wave, &asteroidsDestroyed);
                    } else if (menuOption == 1) {
                        // BUG FIX #7: actually enter HOW_TO_PLAY
                        gameState = HOW_TO_PLAY;
                    } else if (menuOption == 2) {
                        CloseAudioDevice();
                        CloseWindow();
                        return 0;
                    }
                }
                break;

            // BUG FIX #7: implement HOW_TO_PLAY screen logic
            case HOW_TO_PLAY:
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) ||
                    IsKeyPressed(KEY_BACKSPACE)) {
                    gameState = MENU;
                }
                break;

            // -------------------------------------------------------------------
            case PLAYING:
            case BOSS_FIGHT: {
                // Movement
                if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) player.x -= 500.0f * dt;
                if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) player.x += 500.0f * dt;
                player.x = fmaxf(20, fminf(player.x, SCREEN_WIDTH - player.width - 20));

                // Shooting
                if (player.shootCooldown > 0) {
                    player.shootCooldown -= dt;
                }
                float shootDelay = player.hasRapidFire ? 0.08f : 0.2f;
                if (player.shootCooldown <= 0) {
                    if (IsKeyDown(KEY_SPACE) || IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                        int bulletsToShoot = (player.weaponLevel == 1) ? 1 :
                                            (player.weaponLevel == 2) ? 2 : 3;
                        for (int b = 0; b < bulletsToShoot; b++) {
                            for (int i = 0; i < MAX_BULLETS; i++) {
                                if (!bullets[i].active) {
                                    float offset = (b - (bulletsToShoot - 1) / 2.0f) * 10;
                                    bullets[i].x = player.x + player.width / 2.0f + offset;
                                    bullets[i].y = player.y;
                                    bullets[i].vx = 0;
                                    bullets[i].vy = -600;
                                    bullets[i].radius = 4;
                                    bullets[i].active = true;
                                    bullets[i].life = 120;
                                    bullets[i].isHoming = player.hasHoming;
                                    bullets[i].color = player.hasHoming ? (Color){255, 100, 255, 255} : YELLOW;
                                    break;
                                }
                            }
                        }
                        player.shootCooldown = shootDelay;
                    }
                }

                // Invincibility countdown
                if (player.isInvincible) {
                    player.invincibilityTimer--;
                    if (player.invincibilityTimer <= 0) player.isInvincible = false;
                }

                // Update bullets
                for (int i = 0; i < MAX_BULLETS; i++) {
                    if (!bullets[i].active) continue;

                    if (bullets[i].isHoming) {
                        float nearestDist = 1000;
                        int nearest = -1;
                        for (int j = 0; j < MAX_ASTEROIDS; j++) {
                            if (asteroids[j].active) {
                                float dx = asteroids[j].x - bullets[i].x;
                                float dy = asteroids[j].y - bullets[i].y;
                                float dist = sqrtf(dx*dx + dy*dy);
                                if (dist < nearestDist) { nearestDist = dist; nearest = j; }
                            }
                        }
                        if (nearest != -1 && nearestDist < 300) {
                            float dx = asteroids[nearest].x - bullets[i].x;
                            float dy = asteroids[nearest].y - bullets[i].y;
                            float dist = sqrtf(dx*dx + dy*dy);
                            if (dist > 0.1f) {
                                bullets[i].vx += (dx / dist) * 200.0f * dt;
                                bullets[i].vy += (dy / dist) * 200.0f * dt;
                                float speed = sqrtf(bullets[i].vx*bullets[i].vx + bullets[i].vy*bullets[i].vy);
                                if (speed > 800) {
                                    bullets[i].vx = (bullets[i].vx / speed) * 800;
                                    bullets[i].vy = (bullets[i].vy / speed) * 800;
                                }
                            }
                        }
                    }

                    bullets[i].x += bullets[i].vx * dt;
                    bullets[i].y += bullets[i].vy * dt;
                    bullets[i].life--;

                    if (bullets[i].y < -50 || bullets[i].x < -50 ||
                        bullets[i].x > SCREEN_WIDTH + 50 || bullets[i].life <= 0) {
                        bullets[i].active = false;
                    }
                }

                // Update asteroids
                for (int i = 0; i < MAX_ASTEROIDS; i++) {
                    if (!asteroids[i].active) continue;

                    asteroids[i].x += asteroids[i].vx * 200.0f * dt;
                    asteroids[i].y += asteroids[i].vy * 200.0f * dt;
                    asteroids[i].rotation += asteroids[i].rotationSpeed;

                    // Wrap
                    if (asteroids[i].x < -asteroids[i].radius) asteroids[i].x = SCREEN_WIDTH + asteroids[i].radius;
                    if (asteroids[i].x > SCREEN_WIDTH + asteroids[i].radius) asteroids[i].x = -asteroids[i].radius;
                    if (asteroids[i].y < -asteroids[i].radius) asteroids[i].y = SCREEN_HEIGHT + asteroids[i].radius;
                    if (asteroids[i].y > SCREEN_HEIGHT + asteroids[i].radius) asteroids[i].y = -asteroids[i].radius;

                    // Bullet collision
                    for (int j = 0; j < MAX_BULLETS; j++) {
                        if (!bullets[j].active) continue;
                        float dx = bullets[j].x - asteroids[i].x;
                        float dy = bullets[j].y - asteroids[i].y;
                        if (sqrtf(dx*dx + dy*dy) < asteroids[i].radius + bullets[j].radius) {
                            bullets[j].active = false;
                            asteroids[i].health--;
                            CreateExplosion(asteroids[i].x, asteroids[i].y, ORANGE, particles, MAX_PARTICLES);

                            if (asteroids[i].health <= 0) {
                                int points = (asteroids[i].type == 0) ? 100 :
                                             (asteroids[i].type == 1) ? 150 :
                                             (asteroids[i].type == 2) ? 200 : 125;
                                // BUG FIX #5: avoid integer truncation — multiply before divide
                                score += (points * 2) / ((asteroids[i].size + 1) * 2);
                                asteroidsDestroyed++;

                                // Power-up drop
                                if (rand() % 100 < 10) {
                                    for (int p = 0; p < MAX_POWERUPS; p++) {
                                        if (!powerups[p].active) {
                                            powerups[p].x = asteroids[i].x;
                                            powerups[p].y = asteroids[i].y;
                                            powerups[p].radius = 12;
                                            powerups[p].type = rand() % 5;
                                            powerups[p].active = true;
                                            powerups[p].life = 10;
                                            if      (powerups[p].type == 0) powerups[p].color = (Color){0, 255, 255, 255};
                                            else if (powerups[p].type == 1) powerups[p].color = (Color){0, 255, 0, 255};
                                            else if (powerups[p].type == 2) powerups[p].color = (Color){255, 0, 255, 255};
                                            else if (powerups[p].type == 3) powerups[p].color = (Color){255, 80, 80, 255};
                                            else                            powerups[p].color = (Color){255, 255, 0, 255};
                                            break;
                                        }
                                    }
                                }

                                // Splitting / child spawns
                                if (asteroids[i].type == 3 && asteroids[i].size < 2) {
                                    SpawnAsteroid(3, asteroids[i].size + 1, asteroids[i].x + 15, asteroids[i].y + 15, asteroids, MAX_ASTEROIDS);
                                    SpawnAsteroid(3, asteroids[i].size + 1, asteroids[i].x - 15, asteroids[i].y - 15, asteroids, MAX_ASTEROIDS);
                                } else if (asteroids[i].type != 3) {
                                    // Normal/fast/healthy — break into smaller pieces
                                    if (asteroids[i].size == 0) {
                                        SpawnAsteroid(asteroids[i].type, 1, asteroids[i].x + 20, asteroids[i].y + 20, asteroids, MAX_ASTEROIDS);
                                        SpawnAsteroid(asteroids[i].type, 1, asteroids[i].x - 20, asteroids[i].y - 20, asteroids, MAX_ASTEROIDS);
                                    } else if (asteroids[i].size == 1) {
                                        SpawnAsteroid(asteroids[i].type, 2, asteroids[i].x + 15, asteroids[i].y + 15, asteroids, MAX_ASTEROIDS);
                                        SpawnAsteroid(asteroids[i].type, 2, asteroids[i].x - 15, asteroids[i].y - 15, asteroids, MAX_ASTEROIDS);
                                    }
                                }

                                // BUG FIX #4: deactivate BEFORE checking wave completion
                                asteroids[i].active = false;
                            }
                            break;  // bullet consumed
                        }
                    }

                    // Player collision
                    if (!player.isInvincible && asteroids[i].active) {
                        float dx = player.x + player.width / 2.0f - asteroids[i].x;
                        float dy = player.y + player.height / 2.0f - asteroids[i].y;
                        if (sqrtf(dx*dx + dy*dy) < asteroids[i].radius + player.width / 2.0f) {
                            if (player.hasShield) {
                                player.shieldHealth--;
                                if (player.shieldHealth <= 0) player.hasShield = false;
                                // BUG FIX #14: grant brief invincibility after shield absorbs a hit
                                player.isInvincible = true;
                                player.invincibilityTimer = 30;
                                CreateExplosion(asteroids[i].x, asteroids[i].y, GREEN, particles, MAX_PARTICLES);
                            } else {
                                player.lives--;
                                player.isInvincible = true;
                                player.invincibilityTimer = 60;
                                player.hitFlash = 0.5f;
                                // BUG FIX #10: reduced cameraShake from 5→1.5
                                cameraShake = 1.5f;
                                CreateExplosion(asteroids[i].x, asteroids[i].y, RED, particles, MAX_PARTICLES);
                                if (player.lives <= 0) {
                                    gameState = GAME_OVER;
                                    if (score > highScore) highScore = score;
                                }
                            }
                            asteroids[i].active = false;
                        }
                    }
                }

                // BUG FIX #4: check wave completion AFTER all asteroids updated
                if (gameState == PLAYING) {
                    int activeCount = 0;
                    for (int k = 0; k < MAX_ASTEROIDS; k++) if (asteroids[k].active) activeCount++;
                    if (activeCount == 0) {
                        wave++;
                        if (wave % 5 == 0) {
                            gameState = BOSS_FIGHT;
                            SpawnBoss(&boss, wave);
                        } else {
                            SpawnWave(wave, asteroids, MAX_ASTEROIDS);
                        }
                    }
                }

                // Boss fight
                if (gameState == BOSS_FIGHT && boss.active) {
                    boss.x += boss.vx * 150.0f * dt;
                    if (boss.x < boss.radius || boss.x > SCREEN_WIDTH - boss.radius) boss.vx = -boss.vx;

                    // BUG FIX #15: implement boss phase 2 at 50% health
                    int halfHP = boss.maxHealth / 2;
                    if (boss.phase == 1 && boss.health <= halfHP) {
                        boss.phase = 2;
                        boss.vx *= 1.8f;            // faster movement
                        boss.color = (Color){255, 50, 50, 255};
                    }

                    boss.attackCooldown -= dt;
                    if (boss.attackCooldown <= 0) {
                        int shots = (boss.phase == 2) ? 5 : 3;
                        for (int i = 0; i < shots; i++) {
                            SpawnAsteroid(1, 1, boss.x + (i - shots/2) * 25, boss.y + 50, asteroids, MAX_ASTEROIDS);
                        }
                        boss.attackCooldown = (boss.phase == 2) ? 1.2f : 2.0f;
                    }

                    // Bullets hitting boss
                    for (int i = 0; i < MAX_BULLETS; i++) {
                        if (!bullets[i].active) continue;
                        float dx = bullets[i].x - boss.x;
                        float dy = bullets[i].y - boss.y;
                        if (sqrtf(dx*dx + dy*dy) < boss.radius + bullets[i].radius) {
                            bullets[i].active = false;
                            boss.health--;
                            CreateExplosion(boss.x, boss.y, VIOLET, particles, MAX_PARTICLES);
                            score += 50;
                            if (boss.health <= 0) {
                                boss.active = false;
                                gameState = PLAYING;
                                score += 1000;
                                wave++;
                                SpawnWave(wave, asteroids, MAX_ASTEROIDS);
                                CreateExplosion(boss.x, boss.y, YELLOW, particles, MAX_PARTICLES);
                            }
                        }
                    }
                }

                // Power-ups
                for (int i = 0; i < MAX_POWERUPS; i++) {
                    if (!powerups[i].active) continue;
                    powerups[i].life -= dt;
                    if (powerups[i].life <= 0) { powerups[i].active = false; continue; }

                    float dx = player.x + player.width / 2.0f - powerups[i].x;
                    float dy = player.y + player.height / 2.0f - powerups[i].y;
                    // BUG FIX #3: use actual hitbox sizes
                    if (sqrtf(dx*dx + dy*dy) < player.width / 2.0f + powerups[i].radius) {
                        if (powerups[i].type == 0) { player.hasRapidFire = true; player.rapidFireTimer = 10; }
                        else if (powerups[i].type == 1) { player.hasShield = true; player.shieldHealth = 3; player.shieldTimer = 15; }
                        else if (powerups[i].type == 2) { player.hasHoming = true; player.homingTimer = 8; }
                        else if (powerups[i].type == 3) {
                            // BUG FIX #13: use IMIN instead of fmin on integers
                            player.lives = IMIN(player.lives + 1, player.maxLives);
                        } else {
                            // BUG FIX #13: use IMIN instead of fmin on integers
                            player.weaponLevel = IMIN(player.weaponLevel + 1, 3);
                        }
                        powerups[i].active = false;
                        CreateExplosion(powerups[i].x, powerups[i].y, GREEN, particles, MAX_PARTICLES);
                    }
                }

                // Particles
                for (int i = 0; i < MAX_PARTICLES; i++) {
                    if (!particles[i].active) continue;
                    particles[i].x += particles[i].vx * dt * 60.0f;
                    particles[i].y += particles[i].vy * dt * 60.0f;
                    particles[i].life -= dt * 2.0f;
                    if (particles[i].life <= 0) particles[i].active = false;
                }

                if (IsKeyPressed(KEY_P)) gameState = PAUSED;
            } break;

            // -------------------------------------------------------------------
            case GAME_OVER:
                // Keep draining particles so the explosion finishes playing
                for (int i = 0; i < MAX_PARTICLES; i++) {
                    if (!particles[i].active) continue;
                    particles[i].x += particles[i].vx * dt * 60.0f;
                    particles[i].y += particles[i].vy * dt * 60.0f;
                    particles[i].life -= dt * 2.0f;
                    if (particles[i].life <= 0) particles[i].active = false;
                }
                if (IsKeyPressed(KEY_ENTER)) gameState = MENU;
                if (IsKeyPressed(KEY_R)) {
                    gameState = PLAYING;
                    // BUG FIX #8: full reset clears all arrays and player state
                    FullReset(&player, asteroids, bullets, particles, powerups,
                              &boss, &score, &wave, &asteroidsDestroyed);
                }
                break;

            // -------------------------------------------------------------------
            case PAUSED:
                if (IsKeyPressed(KEY_P)) gameState = PLAYING;
                break;
        }

        // -----------------------------------------------------------------------
        // DRAW
        // -----------------------------------------------------------------------
        BeginDrawing();
        ClearBackground(BLACK);

        // Stars — BUG FIX #2: draw at the already-updated stars[i].x (no local copy needed)
        for (int i = 0; i < 200; i++) {
            DrawCircle((int)(stars[i].x + cameraOffset.x),
                       (int)(stars[i].y + cameraOffset.y),
                       (int)stars[i].size, WHITE);
        }

        // Particles
        for (int i = 0; i < MAX_PARTICLES; i++) {
            if (particles[i].active) {
                DrawCircle((int)(particles[i].x + cameraOffset.x),
                           (int)(particles[i].y + cameraOffset.y),
                           (int)particles[i].radius, particles[i].color);
            }
        }

        // Power-ups
        for (int i = 0; i < MAX_POWERUPS; i++) {
            if (!powerups[i].active) continue;
            DrawCircle((int)powerups[i].x, (int)powerups[i].y, (int)powerups[i].radius, powerups[i].color);
            DrawCircleLines((int)powerups[i].x, (int)powerups[i].y, (int)powerups[i].radius + 2, WHITE);
            const char* icon = (powerups[i].type == 0) ? "R" :
                               (powerups[i].type == 1) ? "S" :
                               (powerups[i].type == 2) ? "H" :
                               (powerups[i].type == 3) ? "+" : "W";
            DrawText(icon, (int)powerups[i].x - 5, (int)powerups[i].y - 8, 15, WHITE);
        }

        // Asteroids
        for (int i = 0; i < MAX_ASTEROIDS; i++) {
            if (!asteroids[i].active) continue;
            DrawPoly((Vector2){asteroids[i].x + cameraOffset.x, asteroids[i].y + cameraOffset.y},
                     8, asteroids[i].radius, asteroids[i].rotation, asteroids[i].color);
            // Health bar for healthy type
            if (asteroids[i].type == 2 && asteroids[i].health > 1) {
                int maxHP = (asteroids[i].size == 0) ? 6 : (asteroids[i].size == 1) ? 4 : 2;
                float hpPct = (float)asteroids[i].health / (float)maxHP;
                int bx = (int)(asteroids[i].x - 20 + cameraOffset.x);
                int by = (int)(asteroids[i].y - asteroids[i].radius - 10 + cameraOffset.y);
                DrawRectangle(bx, by, 40, 5, RED);
                DrawRectangle(bx, by, (int)(40 * hpPct), 5, GREEN);
            }
        }

        // Boss
        if (gameState == BOSS_FIGHT && boss.active) {
            DrawCircle((int)boss.x, (int)boss.y, (int)boss.radius, boss.color);
            DrawCircleLines((int)boss.x, (int)boss.y, (int)boss.radius + 5, RED);
            // Phase indicator
            const char* phaseLabel = (boss.phase == 2) ? "BOSS [PHASE 2]" : "BOSS";
            DrawText(phaseLabel, (int)boss.x - MeasureText(phaseLabel, 20)/2, (int)boss.y - 10, 20, WHITE);
            float hpPct = (float)boss.health / (float)boss.maxHealth;
            DrawRectangle(SCREEN_WIDTH/2 - 200, 30, 400, 20, DARKGRAY);
            DrawRectangle(SCREEN_WIDTH/2 - 200, 30, (int)(400 * hpPct), 20, (boss.phase == 2) ? RED : MAROON);
            DrawText(TextFormat("BOSS: %d / %d", boss.health, boss.maxHealth),
                    SCREEN_WIDTH/2 - 80, 34, 14, WHITE);
        }

        // Bullets
        for (int i = 0; i < MAX_BULLETS; i++) {
            if (bullets[i].active) {
                DrawCircle((int)(bullets[i].x + cameraOffset.x),
                           (int)(bullets[i].y + cameraOffset.y),
                           (int)bullets[i].radius, bullets[i].color);
            }
        }

        // Player ship
        Color playerColor = (player.hitFlash > 0) ? RED :
                            (player.isInvincible && (player.invincibilityTimer % 10) < 5) ? (Color){200,200,200,255} : SKYBLUE;

        Vector2 shipTip   = {player.x + player.width/2.0f + cameraOffset.x, player.y + cameraOffset.y};
        Vector2 shipLeft  = {player.x + 8 + cameraOffset.x,                  player.y + player.height + cameraOffset.y};
        Vector2 shipRight = {player.x + player.width - 8 + cameraOffset.x,   player.y + player.height + cameraOffset.y};
        DrawTriangle(shipTip, shipLeft, shipRight, playerColor);

        // Wings
        DrawTriangle(
            (Vector2){player.x + 5 + cameraOffset.x,            player.y + 20 + cameraOffset.y},
            (Vector2){player.x + cameraOffset.x,                 player.y + player.height - 5 + cameraOffset.y},
            (Vector2){player.x + 15 + cameraOffset.x,            player.y + player.height - 5 + cameraOffset.y},
            playerColor);
        DrawTriangle(
            (Vector2){player.x + player.width - 5 + cameraOffset.x,  player.y + 20 + cameraOffset.y},
            (Vector2){player.x + player.width - 15 + cameraOffset.x, player.y + player.height - 5 + cameraOffset.y},
            (Vector2){player.x + player.width + cameraOffset.x,       player.y + player.height - 5 + cameraOffset.y},
            playerColor);

        // Engine flame
        if ((int)(gameTime * 20) % 2 == 0) {
            DrawCircle((int)(player.x + player.width/2 + cameraOffset.x),
                       (int)(player.y + player.height + 5 + cameraOffset.y), 6, ORANGE);
            DrawCircle((int)(player.x + player.width/2 + cameraOffset.x),
                       (int)(player.y + player.height + 8 + cameraOffset.y), 4, RED);
        }

        // Shield ring
        if (player.hasShield) {
            // BUG FIX #12: show shield charges remaining, not just a timer ring
            DrawCircleLines((int)(player.x + player.width/2 + cameraOffset.x),
                            (int)(player.y + player.height/2 + cameraOffset.y), 25, GREEN);
            DrawCircle((int)(player.x + player.width/2 + cameraOffset.x),
                       (int)(player.y + player.height/2 + cameraOffset.y), 25, (Color){0, 255, 0, 40});
            for (int c = 0; c < (int)player.shieldHealth; c++) {
                DrawCircle((int)(player.x + player.width/2 + cameraOffset.x) - 8 + c*8,
                           (int)(player.y - 12 + cameraOffset.y), 3, GREEN);
            }
        }

        // Weapon level pips
        if (player.weaponLevel > 1) {
            for (int i = 0; i < player.weaponLevel - 1; i++) {
                DrawCircle((int)(player.x + 5 + i*10 + cameraOffset.x),
                           (int)(player.y - 5 + cameraOffset.y), 3, YELLOW);
            }
        }

        // UI
        DrawText(TextFormat("SCORE: %d", score), 10, 10, 30, WHITE);
        DrawText(TextFormat("BEST: %d", highScore), 10, 45, 20, YELLOW);
        DrawText(TextFormat("WAVE: %d", wave), 10, 70, 20, LIGHTGRAY);

        // Lives as hearts
        for (int i = 0; i < player.lives; i++) {
            DrawCircle(SCREEN_WIDTH - 30 - i * 35, 30, 12, RED);
            DrawCircle(SCREEN_WIDTH - 30 - i * 35, 30, 8, (Color){220,50,50,255});
        }

        // Power-up HUD
        int yOff = 80;
        if (player.hasRapidFire) { DrawText(TextFormat("RAPID FIRE: %.1f", player.rapidFireTimer), SCREEN_WIDTH-200, yOff, 15, SKYBLUE);   yOff += 20; }
        if (player.hasShield)    { DrawText(TextFormat("SHIELD: %d hit(s)", (int)player.shieldHealth), SCREEN_WIDTH-200, yOff, 15, GREEN); yOff += 20; }
        if (player.hasHoming)    { DrawText(TextFormat("HOMING: %.1f", player.homingTimer), SCREEN_WIDTH-200, yOff, 15, VIOLET); }

        DrawText("< > : Move | SPACE : Shoot | P : Pause", 10, SCREEN_HEIGHT - 25, 15, LIGHTGRAY);

        // ---- Overlay screens ----

        if (gameState == MENU) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0,0,0,200});
            DrawText("ASTEROID SHOOTER", SCREEN_WIDTH/2 - 200, 100, 50, YELLOW);
            DrawText("DELUXE EDITION",   SCREEN_WIDTH/2 - 120, 160, 30, ORANGE);
            for (int i = 0; i < 3; i++) {
                Color c = (i == menuOption) ? YELLOW : WHITE;
                DrawText(menuItems[i], SCREEN_WIDTH/2 - 60, 280 + i*50, 25, c);
                if (i == menuOption) {
                    DrawText(">", SCREEN_WIDTH/2 - 90, 280 + i*50, 25, YELLOW);
                    DrawText("<", SCREEN_WIDTH/2 + 50, 280 + i*50, 25, YELLOW);
                }
            }
            DrawText("Press ENTER to select", SCREEN_WIDTH/2 - 100, 500, 20, LIGHTGRAY);
        }

        // BUG FIX #7: draw HOW_TO_PLAY screen
        if (gameState == HOW_TO_PLAY) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0,0,0,230});
            DrawText("HOW TO PLAY", SCREEN_WIDTH/2 - MeasureText("HOW TO PLAY",40)/2, 50, 40, YELLOW);

            int tx = 80, ty = 120, ts = 20, gap = 34;
            DrawText("MOVEMENT", tx, ty, ts+2, ORANGE); ty += gap;
            DrawText("Arrow Keys or A / D  —  Move ship left & right", tx, ty, ts, WHITE); ty += gap + 8;

            DrawText("SHOOTING", tx, ty, ts+2, ORANGE); ty += gap;
            DrawText("SPACE or Left Click  —  Fire bullets", tx, ty, ts, WHITE); ty += gap;
            DrawText("Upgrade weapons to fire 2 or 3 bullets at once!", tx, ty, ts, LIGHTGRAY); ty += gap + 8;

            DrawText("POWER-UPS (collect by flying into them)", tx, ty, ts+2, ORANGE); ty += gap;
            DrawCircle(tx + 10, ty + 8, 8, SKYBLUE);    DrawText("R  —  Rapid Fire (faster shooting)", tx+28, ty, ts, WHITE); ty += gap;
            DrawCircle(tx + 10, ty + 8, 8, GREEN);   DrawText("S  —  Shield (absorbs 3 hits)",       tx+28, ty, ts, WHITE); ty += gap;
            DrawCircle(tx + 10, ty + 8, 8, VIOLET);  DrawText("H  —  Homing Bullets",                tx+28, ty, ts, WHITE); ty += gap;
            DrawCircle(tx + 10, ty + 8, 8, (Color){255,80,80,255}); DrawText("+  —  Extra Life",     tx+28, ty, ts, WHITE); ty += gap;
            DrawCircle(tx + 10, ty + 8, 8, YELLOW);  DrawText("W  —  Weapon Level Up (max 3)",       tx+28, ty, ts, WHITE); ty += gap + 8;

            DrawText("ENEMIES", tx, ty, ts+2, ORANGE); ty += gap;
            DrawText("Gray  — Normal     VIOLET — Fast     Green — Armoured", tx, ty, ts, WHITE); ty += gap;
            DrawText("Orange — Splits into smaller pieces on death",          tx, ty, ts, WHITE); ty += gap;
            DrawText("Every 5th wave: a BOSS with 2 phases!", tx, ty, ts, RED); ty += gap + 8;

            DrawText("P — Pause    ENTER / ESC — Back to Menu",
                     SCREEN_WIDTH/2 - MeasureText("P — Pause    ENTER / ESC — Back to Menu", 18)/2,
                     SCREEN_HEIGHT - 45, 18, LIGHTGRAY);
            DrawText("Press ENTER or ESC to go back",
                     SCREEN_WIDTH/2 - MeasureText("Press ENTER or ESC to go back", 18)/2,
                     SCREEN_HEIGHT - 22, 18, GRAY);
        }

        if (gameState == GAME_OVER) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0,0,0,200});
            DrawText("GAME OVER!", SCREEN_WIDTH/2 - 100, 200, 50, RED);
            DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH/2 - 80, 280, 30, WHITE);
            if (score >= highScore && score > 0)
                DrawText("NEW HIGH SCORE!", SCREEN_WIDTH/2 - MeasureText("NEW HIGH SCORE!",25)/2, 320, 25, GOLD);
            DrawText(TextFormat("BEST: %d", highScore), SCREEN_WIDTH/2 - 60, 355, 22, YELLOW);
            DrawText("R — Restart   ENTER — Menu", SCREEN_WIDTH/2 - MeasureText("R — Restart   ENTER — Menu",20)/2, 420, 20, LIGHTGRAY);
        }

        if (gameState == PAUSED) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){0,0,0,150});
            DrawText("PAUSED", SCREEN_WIDTH/2 - 60, SCREEN_HEIGHT/2 - 30, 40, WHITE);
            DrawText("Press P to Resume", SCREEN_WIDTH/2 - MeasureText("Press P to Resume",20)/2, SCREEN_HEIGHT/2 + 20, 20, LIGHTGRAY);
        }

        EndDrawing();
    }

    CloseAudioDevice();
    CloseWindow();
    return 0;
}
