#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <time.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600

// Ball structure with physics properties
typedef struct {
    float x, y;
    float vx, vy;
    float radius;
    float spin;        // Angular momentum (affects bounce angles)
    float gravity;     // Downward pull
    float bounce;      // Bounciness factor
    Color color;
} Ball;

// Power-up structure
typedef struct {
    float x, y;
    float radius;
    int type;          // 0 = grow paddle, 1 = shrink enemy, 2 = multi-ball, 3 = slow-mo
    bool active;
    Color color;
} PowerUp;

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "PHYSICS PONG - Advanced Edition");
    SetTargetFPS(60);
    srand(time(NULL));
    
    // Paddles with physics
    float playerY = SCREEN_HEIGHT/2;
    float computerY = SCREEN_HEIGHT/2;
    float playerSpeed = 7;
    float computerSpeed = 5;
    
    // Paddle sizes (can change with power-ups)
    float paddleWidth = 15;
    float playerHeight = 100;
    float computerHeight = 100;
    
    // Ball (with REAL physics!)
    Ball ball = {
        .x = SCREEN_WIDTH/2,
        .y = SCREEN_HEIGHT/2,
        .vx = (rand() % 2 == 0) ? 5 : -5,
        .vy = (rand() % 7) - 3,  // Random starting angle
        .radius = 8,
        .spin = 0,
        .gravity = 0.15,      // Downward pull!
        .bounce = 0.95,
        .color = WHITE
    };
    
    // Multiple balls (for power-up)
    Ball balls[5];
    int ballCount = 1;
    balls[0] = ball;
    
    // Power-ups
    PowerUp powerups[10];
    int powerupCount = 0;
    
    // Scores
    int playerScore = 0;
    int computerScore = 0;
    
    // Special effects
    float slowMotion = 1.0;
    int slowMotionTimer = 0;
    
    // Game state
    int gameState = 0; // 0 = playing, 1 = goal scored
    int goalTimer = 0;
    int lastScorer = 0; // 1 = player, 2 = computer
    
    while (!WindowShouldClose()) {
        float dt = GetFrameTime() * slowMotion;
        
        // ----- INPUT WITH PHYSICS -----
        if (IsKeyDown(KEY_UP)) playerY -= playerSpeed * dt * 60;
        if (IsKeyDown(KEY_DOWN)) playerY += playerSpeed * dt * 60;
        if (IsKeyPressed(KEY_R)) {  // Reset game
            playerScore = computerScore = 0;
            ballCount = 1;
            balls[0] = ball;
            playerHeight = 100;
            computerHeight = 100;
            slowMotion = 1.0;
            slowMotionTimer = 0;
        }
        
        // Keep paddles on screen
        playerY = fmax(0, fmin(playerY, SCREEN_HEIGHT - playerHeight));
        computerY = fmax(0, fmin(computerY, SCREEN_HEIGHT - computerHeight));
        
        // ----- AI WITH IMPROVED PHYSICS -----
        if (ballCount > 0) {
            float predictedY = balls[0].y + balls[0].vy * (fabs(SCREEN_WIDTH - balls[0].x - 50) / fabs(balls[0].vx + 0.1));
            predictedY = fmax(predictedY, 0);
            predictedY = fmin(predictedY, SCREEN_HEIGHT - computerHeight);
            
            if (predictedY > computerY + computerHeight/2) computerY += computerSpeed * dt * 60;
            if (predictedY < computerY + computerHeight/2) computerY -= computerSpeed * dt * 60;
            computerY = fmax(0, fmin(computerY, SCREEN_HEIGHT - computerHeight));
        }
        
        // ----- BALL PHYSICS LOOP -----
        for (int i = 0; i < ballCount; i++) {
            // Apply gravity and spin
            balls[i].vy += balls[i].gravity * dt * 60;
            balls[i].vx += balls[i].spin * 0.05;
            
            // Update position
            balls[i].x += balls[i].vx * dt * 60;
            balls[i].y += balls[i].vy * dt * 60;
            
            // Spin decreases over time (air resistance)
            balls[i].spin *= 0.99;
            
            // Ball color changes with speed
            float speed = sqrt(balls[i].vx*balls[i].vx + balls[i].vy*balls[i].vy);
            balls[i].color.r = 100 + (int)(155 * fmin(1, speed/15));
            balls[i].color.g = 100 + (int)(155 * fmin(1, speed/10));
            balls[i].color.b = 255;
            
            // ----- COLLISION WITH TOP/BOTTOM WALLS -----
            if (balls[i].y - balls[i].radius < 0) {
                balls[i].y = balls[i].radius;
                balls[i].vy = -balls[i].vy * 0.98;
                balls[i].spin += (rand() % 10 - 5) / 10.0;
            }
            if (balls[i].y + balls[i].radius > SCREEN_HEIGHT) {
                balls[i].y = SCREEN_HEIGHT - balls[i].radius;
                balls[i].vy = -balls[i].vy * 0.98;
                balls[i].spin += (rand() % 10 - 5) / 10.0;
            }
            
            // ----- PLAYER PADDLE COLLISION (LEFT SIDE) -----
            if (balls[i].x - balls[i].radius < 30 + paddleWidth && 
                balls[i].x + balls[i].radius > 30 &&
                balls[i].y + balls[i].radius > playerY && 
                balls[i].y - balls[i].radius < playerY + playerHeight) {
                
                // Calculate hit position (center is 0, top is -1, bottom is 1)
                float hitPos = (balls[i].y - (playerY + playerHeight/2)) / (playerHeight/2);
                
                // Change angle based on hit position
                float angle = hitPos * 1.2;
                float currentSpeed = sqrt(balls[i].vx*balls[i].vx + balls[i].vy*balls[i].vy);
                currentSpeed = fmin(currentSpeed + 0.8, 18);
                
                balls[i].vx = fabs(currentSpeed * cos(angle));
                balls[i].vy = currentSpeed * sin(angle) + balls[i].spin * 0.5;
                
                // Add spin based on paddle movement
                if (IsKeyDown(KEY_UP)) balls[i].spin -= 0.3;
                if (IsKeyDown(KEY_DOWN)) balls[i].spin += 0.3;
                
                // Push ball away from paddle
                balls[i].x = 30 + paddleWidth + balls[i].radius;
            }
            
            // ----- COMPUTER PADDLE COLLISION (RIGHT SIDE) -----
            if (balls[i].x + balls[i].radius > SCREEN_WIDTH - 30 - paddleWidth &&
                balls[i].x - balls[i].radius < SCREEN_WIDTH - 30 &&
                balls[i].y + balls[i].radius > computerY && 
                balls[i].y - balls[i].radius < computerY + computerHeight) {
                
                float hitPos = (balls[i].y - (computerY + computerHeight/2)) / (computerHeight/2);
                float angle = hitPos * 1.2;
                float currentSpeed = sqrt(balls[i].vx*balls[i].vx + balls[i].vy*balls[i].vy);
                currentSpeed = fmin(currentSpeed + 0.8, 18);
                
                balls[i].vx = -fabs(currentSpeed * cos(angle));
                balls[i].vy = currentSpeed * sin(angle) + balls[i].spin * 0.5;
                
                balls[i].x = SCREEN_WIDTH - 30 - paddleWidth - balls[i].radius;
            }
            
            // ----- SCORING (when ball passes paddles) -----
            if (balls[i].x + balls[i].radius < 0) {
                // Computer scores
                computerScore++;
                lastScorer = 2;
                gameState = 1;
                goalTimer = 60;
                
                // Reset ball
                balls[i].x = SCREEN_WIDTH/2;
                balls[i].y = SCREEN_HEIGHT/2;
                balls[i].vx = (rand() % 2 == 0) ? 5 : -5;
                balls[i].vy = (rand() % 7) - 3;
                balls[i].spin = 0;
            }
            else if (balls[i].x - balls[i].radius > SCREEN_WIDTH) {
                // Player scores
                playerScore++;
                lastScorer = 1;
                gameState = 1;
                goalTimer = 60;
                
                // Reset ball
                balls[i].x = SCREEN_WIDTH/2;
                balls[i].y = SCREEN_HEIGHT/2;
                balls[i].vx = (rand() % 2 == 0) ? 5 : -5;
                balls[i].vy = (rand() % 7) - 3;
                balls[i].spin = 0;
            }
        }
        
        // Update goal timer
        if (goalTimer > 0) {
            goalTimer--;
            if (goalTimer == 0) gameState = 0;
        }
        
        // ----- POWER-UP SPAWNING (every 5 seconds) -----
        if (rand() % 300 == 0 && powerupCount < 10 && gameState == 0) {
            powerups[powerupCount].x = rand() % (SCREEN_WIDTH - 200) + 100;
            powerups[powerupCount].y = rand() % (SCREEN_HEIGHT - 100) + 50;
            powerups[powerupCount].radius = 12;
            powerups[powerupCount].type = rand() % 4;
            powerups[powerupCount].active = true;
            
            // Color based on type
            if (powerups[powerupCount].type == 0) powerups[powerupCount].color = GREEN;
            else if (powerups[powerupCount].type == 1) powerups[powerupCount].color = RED;
            else if (powerups[powerupCount].type == 2) powerups[powerupCount].color = BLUE;
            else powerups[powerupCount].color = PURPLE;
            
            powerupCount++;
        }
        
        // ----- POWER-UP COLLECTION -----
        for (int i = 0; i < powerupCount; i++) {
            if (!powerups[i].active) continue;
            
            // Check collision with player paddle
            if (powerups[i].x < 30 + paddleWidth + 20 && 
                powerups[i].x > 30 - 20 &&
                powerups[i].y > playerY - 20 && 
                powerups[i].y < playerY + playerHeight + 20) {
                
                if (powerups[i].type == 0) {  // Grow player paddle
                    playerHeight = fmin(playerHeight + 30, 200);
                } else if (powerups[i].type == 1) {  // Shrink computer
                    computerHeight = fmax(computerHeight - 20, 40);
                } else if (powerups[i].type == 2) {  // Multi-ball
                    if (ballCount < 5) {
                        balls[ballCount] = balls[0];
                        balls[ballCount].vx = (rand() % 2 == 0) ? 6 : -6;
                        balls[ballCount].vy = (rand() % 7) - 3;
                        ballCount++;
                    }
                } else {  // Slow motion
                    slowMotion = 0.3;
                    slowMotionTimer = 300;
                }
                
                powerups[i].active = false;
            }
        }
        
        // Update slow motion timer
        if (slowMotionTimer > 0) {
            slowMotionTimer--;
            if (slowMotionTimer == 0) slowMotion = 1.0;
        }
        
        // ----- DRAW EVERYTHING -----
        BeginDrawing();
        ClearBackground(BLACK);
        
        // Draw fancy court
        for (int i = 0; i < SCREEN_HEIGHT; i += 30) {
            DrawRectangle(SCREEN_WIDTH/2 - 5, i, 10, 15, (Color){100, 100, 200, 150});
        }
        
        // Draw center circle
        DrawCircleLines(SCREEN_WIDTH/2, SCREEN_HEIGHT/2, 50, LIGHTGRAY);
        DrawLine(SCREEN_WIDTH/2, 0, SCREEN_WIDTH/2, SCREEN_HEIGHT, (Color){100,100,200,100});
        
        // Draw paddles
        DrawRectangle(30, playerY, paddleWidth, playerHeight, GREEN);
        DrawRectangle(SCREEN_WIDTH - 45, computerY, paddleWidth, computerHeight, RED);
        
        // Draw all balls with trail effect
        for (int i = 0; i < ballCount; i++) {
            // Trail (velocity lines)
            for (int t = 0; t < 3; t++) {
                float alpha = 0.3 - (t * 0.1);
                DrawLine(balls[i].x, balls[i].y, 
                        balls[i].x - balls[i].vx * (t + 1) * 2, 
                        balls[i].y - balls[i].vy * (t + 1) * 2, 
                        (Color){balls[i].color.r, balls[i].color.g, balls[i].color.b, (unsigned char)(100 * alpha)});
            }
            DrawCircle(balls[i].x, balls[i].y, balls[i].radius, balls[i].color);
        }
        
        // Draw power-ups
        for (int i = 0; i < powerupCount; i++) {
            if (powerups[i].active) {
                DrawCircle(powerups[i].x, powerups[i].y, powerups[i].radius, powerups[i].color);
                DrawCircleLines(powerups[i].x, powerups[i].y, powerups[i].radius + 2, WHITE);
                
                // Draw icon based on type
                if (powerups[i].type == 0) DrawText("+", powerups[i].x - 4, powerups[i].y - 8, 20, WHITE);
                else if (powerups[i].type == 1) DrawText("-", powerups[i].x - 3, powerups[i].y - 8, 20, WHITE);
                else if (powerups[i].type == 2) DrawText("x2", powerups[i].x - 8, powerups[i].y - 8, 15, WHITE);
                else DrawText("S", powerups[i].x - 4, powerups[i].y - 8, 20, WHITE);
            }
        }
        
        // Draw scores
        DrawText(TextFormat("%d", playerScore), SCREEN_WIDTH/4 - 30, 50, 60, GREEN);
        DrawText(TextFormat("%d", computerScore), 3*SCREEN_WIDTH/4 - 30, 50, 60, RED);
        
        // Goal message
        if (gameState == 1) {
            const char* message = (lastScorer == 1) ? "GOAL! Press R to continue" : "GOAL! Press R to continue";
            int textWidth = MeasureText(message, 30);
            DrawText(message, SCREEN_WIDTH/2 - textWidth/2, SCREEN_HEIGHT/2 - 50, 30, YELLOW);
        }
        
        // UI Panel
        DrawRectangle(0, 0, SCREEN_WIDTH, 95, (Color){0, 0, 0, 180});
        DrawText("PHYSICS PONG v2.0 - BLACK HOLE EDITION", 10, 10, 20, LIGHTGRAY);
        DrawText("UP/DOWN: Move | R: Reset | S: Slow-mo", 10, 40, 15, LIGHTGRAY);
        
        if (ballCount > 0) {
            float speed = sqrt(balls[0].vx*balls[0].vx + balls[0].vy*balls[0].vy);
            DrawText(TextFormat("Ball Speed: %.1f | Spin: %.2f | Gravity: %.2f", speed, balls[0].spin, balls[0].gravity), 10, 65, 15, YELLOW);
        }
        DrawText(TextFormat("Balls: %d | Power-ups: %d", ballCount, powerupCount), 10, 80, 12, LIGHTGRAY);
        
        if (slowMotion != 1.0) {
            DrawText("SLOW MOTION ACTIVE!", SCREEN_WIDTH/2 - 130, SCREEN_HEIGHT/2 - 100, 30, PURPLE);
        }
        
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}