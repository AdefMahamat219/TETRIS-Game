#include "raylib.h"
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <stdio.h>

#define SCREEN_WIDTH 900
#define SCREEN_HEIGHT 600
#define BLOCK_SIZE 30
#define ROWS 20
#define COLS 10

// Leaderboard settings
#define NAME_LEN 20
#define LEADERBOARD_SIZE 10

typedef struct {
    int shape[4][4];
    Color color;
} Tetromino;

typedef struct {
    Tetromino current;
    Tetromino next;
    int x, y;
    int board[ROWS][COLS];
    Color boardColors[ROWS][COLS];
    int score;
    int piecesPlaced; // counts tetrominoes placed
    bool gameOver;
    bool active;
    bool powerBonusReady;
    char name[NAME_LEN]; // <-- player name
} Player;

typedef struct {
    char name[NAME_LEN];
    int score;
} Entry;

Tetromino tetrominoes[7];
Player player1, player2;

Entry leaderboard[LEADERBOARD_SIZE];

Texture2D backgroundTexture;
int gameMode = 0;

// Countdown
bool showCountdown = false;
int countdown = 3;
float countdownTimer = 0;

// Pause
bool paused = false;

// Escape handling
bool escapedOnce = false;

// High Score
int highScore = 0;

// App state: 0 = title, 1 = name entry, 2 = playing
int stateApp = 0;
int currentNameEntry = 1; // for versus mode: 1 => entering player1, 2 => player2

// --- High Score file functions (kept) ---
int readHighScore(const char *filename) {
    FILE *file = fopen(filename, "r");
    int highscore = 0;
    if (!file) {
        file = fopen(filename, "w");
        if (file) { fprintf(file, "0"); fclose(file); }
        return 0;
    }
    fscanf(file, "%d", &highscore);
    fclose(file);
    return highscore;
}

void writeHighScore(const char *filename, int score) {
    FILE *file = fopen(filename, "w");
    if (file) { fprintf(file, "%d", score); fclose(file); }
}

void updateHighScore(int score) {
    if (score > highScore) {
        highScore = score;
        writeHighScore("highscore.txt", highScore);
    }
}

// --- Leaderboard functions ---
void readLeaderboard(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        for (int i = 0; i < LEADERBOARD_SIZE; i++) {
            strcpy(leaderboard[i].name, "---");
            leaderboard[i].score = 0;
        }
        file = fopen(filename, "w");
        if (file != NULL) {
            for (int i = 0; i < LEADERBOARD_SIZE; i++) {
                fprintf(file, "%s %d\n", leaderboard[i].name, leaderboard[i].score);
            }
            fclose(file);
        }
        return;
    }
    for (int i = 0; i < LEADERBOARD_SIZE; i++) {
        if (fscanf(file, "%s %d", leaderboard[i].name, &leaderboard[i].score) != 2) {
            strcpy(leaderboard[i].name, "---");
            leaderboard[i].score = 0;
        }
    }
    fclose(file);
}

void writeLeaderboard(const char *filename) {
    FILE *file = fopen(filename, "w");
    if (file != NULL) {
        for (int i = 0; i < LEADERBOARD_SIZE; i++) {
            fprintf(file, "%s %d\n", leaderboard[i].name, leaderboard[i].score);
        }
        fclose(file);
    }
}

// Insert name+score into leaderboard if it beats any of the current top scores.
// Keeps the array sorted descending and writes file.
void updateLeaderboard(const char *playerName, int score) {
    for (int i = 0; i < LEADERBOARD_SIZE; i++) {
        if (score > leaderboard[i].score) {
            for (int j = LEADERBOARD_SIZE - 1; j > i; j--) {
                leaderboard[j] = leaderboard[j - 1];
            }
            strncpy(leaderboard[i].name, playerName, NAME_LEN - 1);
            leaderboard[i].name[NAME_LEN - 1] = '\0';
            leaderboard[i].score = score;
            writeLeaderboard("leaderboard.txt");
            return;
        }
    }
    // If not higher than any entry, do nothing
}

void drawLeaderboard(int x, int y) {
    DrawText("Leaderboard:", x, y, 20, GOLD);
    for (int i = 0; i < LEADERBOARD_SIZE; i++) {
        DrawText(TextFormat("%2d. %-10s %6d", i + 1, leaderboard[i].name, leaderboard[i].score),
                 x, y + 30 + i * 20, 20, WHITE);
    }
}

// --- Draw gem-style block with shading ---
void DrawGemBlock(int x, int y, Color baseColor) {
    DrawRectangle(x, y, BLOCK_SIZE, BLOCK_SIZE, baseColor);
    Color light = ColorBrightness(baseColor, 0.4f);
    Color dark = ColorBrightness(baseColor, -0.4f);
    int s = 4;
    DrawRectangle(x, y, BLOCK_SIZE, s, light);
    DrawRectangle(x, y, s, BLOCK_SIZE, light);
    DrawRectangle(x, y + BLOCK_SIZE - s, BLOCK_SIZE, s, dark);
    DrawRectangle(x + BLOCK_SIZE - s, y, s, BLOCK_SIZE, dark);
    DrawRectangleLines(x, y, BLOCK_SIZE, BLOCK_SIZE, BLACK);
}

// --- Tetromino creation ---
Tetromino createTetromino(int index) {
    Tetromino t = {0};
    int shapes[7][4][4] = {
        {{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}, // I
        {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}, // Z
        {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}, // S
        {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // J
        {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // L
        {{1,1,1,0},{0,1,0,0},{0,0,0,0},{0,0,0,0}}, // T
        {{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}  // O
    };
    Color colors[7] = {RED, GREEN, BLUE, PURPLE, ORANGE, MAROON, GOLD};
    memcpy(t.shape, shapes[index], sizeof(t.shape));
    t.color = colors[index];
    return t;
}

void initTetrominoes() {
    for (int i = 0; i < 7; i++) tetrominoes[i] = createTetromino(i);
}

Tetromino getRandomTetromino() {
    return tetrominoes[rand() % 7];
}

// --- Player initialization ---
void initPlayer(Player *p) {
    memset(p->board, 0, sizeof(p->board));
    memset(p->boardColors, 0, sizeof(p->boardColors));
    p->score = 0;
    p->piecesPlaced = 0;
    p->gameOver = false;
    p->active = true;
    p->powerBonusReady = false;
    p->current = getRandomTetromino();
    p->next = getRandomTetromino();
    p->x = COLS / 2 - 2;
    p->y = 0;
    // Do not touch p->name here (so entered name is preserved)
}

// --- Collision check ---
bool checkCollision(Player *p, Tetromino *t, int x, int y) {
    for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
        if (t->shape[i][j]) {
            int bx = x + j;
            int by = y + i;
            if (bx < 0 || bx >= COLS || by >= ROWS) return true;
            if (by >= 0 && p->board[by][bx]) return true;
        }
    }
    return false;
}

// --- Lock piece ---
void lockPiece(Player *p, Tetromino *t, int x, int y) {
    for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) {
        if (t->shape[i][j]) {
            int bx = x + j;
            int by = y + i;
            if (by >= 0 && by < ROWS && bx >= 0 && bx < COLS) {
                p->board[by][bx] = 1;
                p->boardColors[by][bx] = t->color;
            }
        }
    }
    p->piecesPlaced++;
    if(p->piecesPlaced % 10 == 0) p->powerBonusReady = true;
}

// --- Clear full lines ---
void clearLines(Player *p) {
    for (int i = ROWS - 1; i >= 0; i--) {
        bool full = true;
        for (int j = 0; j < COLS; j++) {
            if (!p->board[i][j]) { full = false; break; }
        }
        if (full) {
            p->score += 1;
            updateHighScore(p->score);

            for (int k = i; k > 0; k--) {
                for (int j = 0; j < COLS; j++) {
                    p->board[k][j] = p->board[k-1][j];
                    p->boardColors[k][j] = p->boardColors[k-1][j];
                }
            }
            for (int j = 0; j < COLS; j++) {
                p->board[0][j] = 0;
                p->boardColors[0][j] = BLACK;
            }
            i++;
        }
    }
}

// --- Rotate ---
Tetromino rotateTetromino(Tetromino t) {
    Tetromino rotated = {0};
    rotated.color = t.color;
    for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) rotated.shape[j][3-i] = t.shape[i][j];
    return rotated;
}

bool tryRotate(Player *p) {
    Tetromino rotated = rotateTetromino(p->current);
    if (!checkCollision(p, &rotated, p->x, p->y)) {
        p->current = rotated;
        return true;
    }
    return false;
}

// --- Draw board & pieces ---
void drawBoard(Player *p, int offsetX) {
    for (int i = 0; i < ROWS; i++)
    for (int j = 0; j < COLS; j++)
        if (p->board[i][j]) DrawGemBlock(offsetX + j*BLOCK_SIZE, i*BLOCK_SIZE, p->boardColors[i][j]);
    DrawRectangleLines(offsetX, 0, COLS*BLOCK_SIZE, ROWS*BLOCK_SIZE, WHITE);
}

void drawPiece(Player *p, int offsetX) {
    for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
        if (p->current.shape[i][j]) {
            int px = p->x + j, py = p->y + i;
            if (py >= 0) DrawGemBlock(offsetX + px*BLOCK_SIZE, py*BLOCK_SIZE, p->current.color);
        }
}

void drawNextPiece(Player *p, int offsetX, int offsetY) {
    DrawText("Next:", offsetX, offsetY-25, 20, WHITE);
    for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++)
        if (p->next.shape[i][j])
            DrawGemBlock(offsetX + j*BLOCK_SIZE, offsetY + i*BLOCK_SIZE, p->next.color);
}

void drawScorePanel(Player *p, int offsetX, int offsetY) {
    DrawText(TextFormat("Score: %d", p->score), offsetX, offsetY, 20, YELLOW);
    DrawText(TextFormat("H_Score: %d", highScore), offsetX, offsetY + 30, 20, GREEN);
    if(p->powerBonusReady){
        if(&player1 == p) DrawText("Power Bonus Ready! Press T", offsetX, offsetY + 60, 15, SKYBLUE);
        else DrawText("Power Bonus Ready! Press Y", offsetX, offsetY + 60, 15, SKYBLUE);
    }
    if (p->gameOver) DrawText("GAME OVER", offsetX, offsetY+80, 20, RED);
}

void drawPauseScreen() {
    DrawRectangle(0,0,SCREEN_WIDTH,SCREEN_HEIGHT,Fade(BLACK,0.6f));
    DrawText("PAUSED", SCREEN_WIDTH/2 -50, SCREEN_HEIGHT/2-20, 40, YELLOW);
}

void drawCountdown(int count) {
    DrawText(TextFormat("%d", count), SCREEN_WIDTH/2 -10, SCREEN_HEIGHT/2-20, 40, RED);
}

// --- Bonus: Clear most filled row ---
int findMostFilledRow(Player *p) {
    int maxFilled=-1, rowIndex=-1;
    for (int i=0;i<ROWS;i++){
        int cnt=0;
        for (int j=0;j<COLS;j++) if(p->board[i][j]) cnt++;
        if(cnt>maxFilled){ maxFilled=cnt; rowIndex=i; }
    }
    return rowIndex;
}



void activatePowerBonus(Player *p, int offsetX){
    int row = findMostFilledRow(p);
    if(row<0) return;

    // White flash effect
    for(int f=0; f<6; f++){
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexture(backgroundTexture,0,0,WHITE);
        drawBoard(p, offsetX);
        for(int j=0;j<COLS;j++)
            DrawGemBlock(offsetX + j*BLOCK_SIZE, row*BLOCK_SIZE, WHITE);
        EndDrawing();
    }

    // Shift rows down
    for(int i=row;i>0;i--){
        for(int j=0;j<COLS;j++){
            p->board[i][j]=p->board[i-1][j];
            p->boardColors[i][j]=p->boardColors[i-1][j];
        }
    }
    for(int j=0;j<COLS;j++){ p->board[0][j]=0; p->boardColors[0][j]=BLACK; }

    p->powerBonusReady=false;
}

// --- Handle one player's input, movement, and bonus ---
// Note: removed leaderboard updates from here; main loop handles final updates.
void updatePlayer(Player *p, float *timer, float dt, int leftKey, int rightKey, int downKey, int rotateKey, int bonusKey, int offsetX) {
    const float speed = 0.5f;
    *timer += dt;

    if(IsKeyPressed(leftKey) && !checkCollision(p, &p->current, p->x-1, p->y)) p->x--;
    if(IsKeyPressed(rightKey) && !checkCollision(p, &p->current, p->x+1, p->y)) p->x++;
    if(IsKeyPressed(downKey) && !checkCollision(p, &p->current, p->x, p->y+1)) p->y++;
    if(IsKeyPressed(rotateKey)) tryRotate(p);

    if(*timer >= speed) {
        *timer = 0;
        if(!checkCollision(p, &p->current, p->x, p->y+1)) p->y++;
        else {
            lockPiece(p, &p->current, p->x, p->y);
            clearLines(p);

            p->current = p->next;
            p->next = getRandomTetromino();
            p->x = COLS/2 - 2;
            p->y = 0;

            if(checkCollision(p, &p->current, p->x, p->y)) {
                // Game over for this player — set flag only (don't update leaderboard here)
                if (!p->gameOver) {
                    p->gameOver = true;
                    // Ensure default name exists, but do NOT insert into leaderboard yet.
                    if (strlen(p->name) == 0) {
                        if (&player1 == p) strncpy(p->name, "Player1", NAME_LEN-1);
                        else strncpy(p->name, "Player2", NAME_LEN-1);
                        p->name[NAME_LEN-1] = '\0';
                    }
                }
            }
        }
    }

    if(p->powerBonusReady && IsKeyPressed(bonusKey)) activatePowerBonus(p, offsetX);

}

// --- Draw all player-related UI ---
void drawPlayerUI(Player *p, int boardOffsetX, int nextOffsetX, int nextOffsetY, int scoreOffsetY) {
    drawBoard(p, boardOffsetX);
    drawPiece(p, boardOffsetX);
    drawNextPiece(p, nextOffsetX, nextOffsetY);
    drawScorePanel(p, nextOffsetX, scoreOffsetY);
}

// --- Name input helper (fills Player->name) ---
void handleNameInput(Player *p) {
    int key = GetCharPressed();
    while (key > 0) {
        if (key >= 32 && key <= 126) {
            int len = strlen(p->name);
            if (len < NAME_LEN - 1) {
                p->name[len] = (char)key;
                p->name[len + 1] = '\0';
            }
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) {
        int len = strlen(p->name);
        if (len > 0) p->name[len - 1] = '\0';
    }
}

// --- Main ---
int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "ADO TETRIS");
    backgroundTexture = LoadTexture("assets/background.png");
    SetTargetFPS(60);
    srand(time(NULL));
    initTetrominoes();

    // init players and leaderboard
    memset(&player1, 0, sizeof(player1));
    memset(&player2, 0, sizeof(player2));
    player1.name[0] = '\0';
    player2.name[0] = '\0';
    initPlayer(&player1);
    initPlayer(&player2);

    // load leaderboard & highscore
    readLeaderboard("leaderboard.txt");
    highScore = readHighScore("highscore.txt");

    float timer1=0, timer2=0;
    bool titleScreen=true;

    // stateApp: 0 = title, 1 = name entry, 2 = playing
    stateApp = 0;
    currentNameEntry = 1;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // Escape / title handling
        if(IsKeyPressed(KEY_ESCAPE)){
            if(titleScreen) break;
            else if(paused) paused = false;
            else if(!escapedOnce){
                escapedOnce = true;
                titleScreen = true;
                gameMode = 0;
                paused = false;
                showCountdown = false;
                stateApp = 0;
            } else break;
        }

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexture(backgroundTexture, 0, 0, WHITE);

        if(titleScreen && stateApp == 0){
            // Title Screen
            DrawText("ADO TETRIS", 300, 150, 50, GOLD);
            DrawText("Press 1 - Solo Mode", 310, 250, 20, WHITE);
            DrawText("Press 2 - Versus Mode", 310, 280, 20, WHITE);
            DrawText("Press ESC to Quit", 310, 310, 20, WHITE);
            DrawText(TextFormat("High Score: %d", highScore), 310, 340, 20, WHITE);

            // Draw leaderboard on menu
            drawLeaderboard(310, 370);

            if(IsKeyPressed(KEY_ONE)){
                // solo mode -> go to name entry
                gameMode = 1;
                stateApp = 1; // name entry
                titleScreen = false;
                player1.name[0] = '\0';
                currentNameEntry = 1;
            } else if(IsKeyPressed(KEY_TWO)){
                // versus mode -> name entry for both players
                gameMode = 2;
                stateApp = 1;
                titleScreen = false;
                player1.name[0] = '\0';
                player2.name[0] = '\0';
                currentNameEntry = 1;
            }
        }
        else if (stateApp == 1) {
            // Name Entry Screen
            if (gameMode == 1) {
                DrawText("Solo Mode - Enter your name:", 240, 200, 30, WHITE);
                DrawText(player1.name[0] ? player1.name : "<type name>", 360, 250, 30, GOLD);
                DrawText("Backspace to erase, Enter to start", 280, 300, 15, LIGHTGRAY);
                handleNameInput(&player1);
                if (IsKeyPressed(KEY_ENTER) && strlen(player1.name) > 0) {
                    initPlayer(&player1); // reset board & pieces but keep name
                    showCountdown = true; countdown = 3; countdownTimer = 0;
                    stateApp = 2; // playing
                }
            } else if (gameMode == 2) {
                if (currentNameEntry == 1) {
                    DrawText("Versus - Player 1: Enter your name:", 200, 200, 28, WHITE);
                    DrawText(player1.name[0] ? player1.name : "<type name>", 360, 250, 30, GOLD);
                    DrawText("Backspace to erase, Enter to continue", 260, 300, 15, LIGHTGRAY);
                    handleNameInput(&player1);
                    if (IsKeyPressed(KEY_ENTER) && strlen(player1.name) > 0) {
                        currentNameEntry = 2;
                    }
                } else {
                    DrawText("Versus - Player 2: Enter your name:", 200, 200, 28, WHITE);
                    DrawText(player2.name[0] ? player2.name : "<type name>", 360, 250, 30, GOLD);
                    DrawText("Backspace to erase, Enter to start", 300, 300, 15, LIGHTGRAY);
                    handleNameInput(&player2);
                    if (IsKeyPressed(KEY_ENTER) && strlen(player2.name) > 0) {
                        initPlayer(&player1);
                        initPlayer(&player2);
                        showCountdown = true; countdown = 3; countdownTimer = 0;
                        stateApp = 2; // playing
                    }
                }
            }
        }
        else {
            // Gameplay screen (stateApp == 2)
            // allow pause
            if(IsKeyPressed(KEY_P)) paused = !paused;

            // Countdown
            if(showCountdown){
                countdownTimer += dt;
                while(countdownTimer >= 1.0f){
                    countdown--;
                    countdownTimer -= 1.0f;
                    if(countdown <= 0) showCountdown = false;
                }
                drawCountdown(countdown);
            } 
            else if(!paused){
                // Update players
                if(gameMode >= 1 && !player1.gameOver)
                    updatePlayer(&player1, &timer1, dt, KEY_LEFT, KEY_RIGHT, KEY_DOWN, KEY_UP, KEY_T, (gameMode==1) ? (SCREEN_WIDTH-COLS*BLOCK_SIZE)/2 : 0);

                if(gameMode == 2 && !player2.gameOver)
                    updatePlayer(&player2, &timer2, dt, KEY_A, KEY_D, KEY_S, KEY_W, KEY_Y, SCREEN_WIDTH/2);
            }

            // Draw players
            if(gameMode == 1){
                int offsetX = (SCREEN_WIDTH-COLS*BLOCK_SIZE)/2;
                drawPlayerUI(&player1, offsetX, offsetX + COLS*BLOCK_SIZE + 20, 40, 200);
            } else if(gameMode == 2){
                drawPlayerUI(&player1, 0, COLS*BLOCK_SIZE + 20, 40, 200);
                drawPlayerUI(&player2, SCREEN_WIDTH/2, SCREEN_WIDTH/2 + COLS*BLOCK_SIZE + 20, 40, 200);

                if(player1.gameOver) DrawText("PLAYER 1 GAME OVER", 20, SCREEN_HEIGHT/2-10, 20, RED);
                if(player2.gameOver) DrawText("PLAYER 2 GAME OVER", SCREEN_WIDTH/2 + 20, SCREEN_HEIGHT/2-10, 20, RED);
            }

            // FINAL: Save to leaderboard based on requested rule:
            // Solo -> when player1.gameOver
            // Versus -> only when both players gameOver
            if (gameMode == 1 && player1.gameOver) {
                // Save player1 if not already saved in leaderboard (we rely on scoreboard only being updated here)
                if (strlen(player1.name) == 0) { strncpy(player1.name, "Player1", NAME_LEN-1); player1.name[NAME_LEN-1] = '\0'; }
                updateLeaderboard(player1.name, player1.score);
                updateHighScore(player1.score);
                // Return to menu
                titleScreen = true;
                stateApp = 0;
                gameMode = 0;
                showCountdown = false;
                paused = false;
                escapedOnce = false;
                readLeaderboard("leaderboard.txt");
                highScore = readHighScore("highscore.txt");
            }

            if (gameMode == 2 && player1.gameOver && player2.gameOver) {
                // Both finished: save both
                if (strlen(player1.name) == 0) { strncpy(player1.name, "Player1", NAME_LEN-1); player1.name[NAME_LEN-1] = '\0'; }
                if (strlen(player2.name) == 0) { strncpy(player2.name, "Player2", NAME_LEN-1); player2.name[NAME_LEN-1] = '\0'; }
                updateLeaderboard(player1.name, player1.score);
                updateLeaderboard(player2.name, player2.score);
                updateHighScore(player1.score);
                updateHighScore(player2.score);
                // Return to menu
                titleScreen = true;
                stateApp = 0;
                gameMode = 0;
                showCountdown = false;
                paused = false;
                escapedOnce = false;
                readLeaderboard("leaderboard.txt");
                highScore = readHighScore("highscore.txt");
            }

            if(paused) drawPauseScreen();
        }

        EndDrawing();
    }

    UnloadTexture(backgroundTexture);
    CloseWindow();
    return 0;
}