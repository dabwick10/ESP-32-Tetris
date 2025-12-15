#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define BTN_LEFT 8
#define BTN_RIGHT 9
#define BTN_ROTATE 10

#define GRID_W 10
#define GRID_H 16
#define BLOCK_SIZE 4
#define PLAYFIELD_W (GRID_W * BLOCK_SIZE)
#define X_OFFSET ((SCREEN_WIDTH - PLAYFIELD_W) / 2)

uint8_t grid[GRID_H][GRID_W];
int pieceX, pieceY, rotation;
uint8_t piece, nextPiece;
unsigned long lastDrop = 0;
const unsigned long DROP_DELAY = 500;
int score = 0, level = 1, linesCleared = 0;
int highScore = 0;
bool gameStarted = false, gameOver = false;

uint8_t bag[7]; int bagIndex = 0;

Preferences prefs;

const uint8_t pieces[7][4][4][4] = {
  {{{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}},{{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}}},
  {{{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}},
  {{{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,1,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}},{{1,1,1,0},{0,0,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{1,1,0,0},{0,0,0,0}}},
  {{{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,0,0},{0,1,1,0},{0,0,0,0}},{{1,1,1,0},{1,0,0,0},{0,0,0,0},{0,0,0,0}},{{1,1,0,0},{0,1,0,0},{0,1,0,0},{0,0,0,0}}},
  {{{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},{{1,1,1,0},{0,1,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{1,1,0,0},{0,1,0,0},{0,0,0,0}}},
  {{{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,0,0,0}},{{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},{{0,1,0,0},{0,1,1,0},{0,0,1,0},{0,0,0,0}}},
  {{{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,0,1,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}},{{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},{{0,0,1,0},{0,1,1,0},{0,1,0,0},{0,0,0,0}}}
};

void shuffleBag(){for(int i=0;i<7;i++) bag[i]=i;for(int i=6;i>0;i--){int j=esp_random()%(i+1);uint8_t t=bag[i];bag[i]=bag[j];bag[j]=t;}bagIndex=0;}
uint8_t drawBagPiece(){if(bagIndex>=7) shuffleBag();return bag[bagIndex++];}
bool collision(int nx,int ny,int r){for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(pieces[piece][r][y][x]){int gx=nx+x,gy=ny+y;if(gx<0||gx>=GRID_W||gy>=GRID_H)return true;if(gy>=0&&grid[gy][gx])return true;}return false;}
void spawnPiece(){piece=nextPiece;rotation=0;pieceX=3;pieceY=0;if(collision(pieceX,pieceY,rotation))gameOver=true;nextPiece=drawBagPiece();}
void lockPiece(){for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(pieces[piece][rotation][y][x])grid[pieceY+y][pieceX+x]=1;score+=10;removeLines();spawnPiece();if(score>highScore){highScore=score;prefs.putInt("highscore",highScore);}}

void removeLines(){for(int y=GRID_H-1;y>=0;y--){bool full=true;for(int x=0;x<GRID_W;x++)if(!grid[y][x])full=false;if(full){for(int anim=0;anim<BLOCK_SIZE;anim++){for(int x=0;x<GRID_W;x++)display.fillRect(X_OFFSET+x*BLOCK_SIZE,y*BLOCK_SIZE+anim,BLOCK_SIZE-1,1,SSD1306_BLACK);display.display();delay(5);}for(int step=0;step<BLOCK_SIZE;step++){for(int yy=y;yy>0;yy--)for(int x=0;x<GRID_W;x++){int aboveY=(yy-1)*BLOCK_SIZE+step;display.fillRect(X_OFFSET+x*BLOCK_SIZE,yy*BLOCK_SIZE+step,BLOCK_SIZE-1,1,grid[yy-1][x]?SSD1306_WHITE:SSD1306_BLACK);}display.display();delay(2);}for(int yy=y;yy>0;yy--)for(int x=0;x<GRID_W;x++)grid[yy][x]=grid[yy-1][x];for(int x=0;x<GRID_W;x++)grid[0][x]=0;score+=100;if(score>highScore){highScore=score;prefs.putInt("highscore",highScore);}linesCleared++;if(linesCleared%10==0&&level<20)level++;y++;}}}

void drawSideBars(){display.fillRect(0,0,X_OFFSET-1,SCREEN_HEIGHT,SSD1306_BLACK);display.drawRect(0,0,X_OFFSET-1,SCREEN_HEIGHT,SSD1306_WHITE);display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(6,10);display.print("SCORE");display.setCursor(6,22);display.print(score);display.fillRect(X_OFFSET+PLAYFIELD_W,0,X_OFFSET,SCREEN_HEIGHT,SSD1306_BLACK);display.drawRect(X_OFFSET+PLAYFIELD_W,0,X_OFFSET,SCREEN_HEIGHT,SSD1306_WHITE);display.setCursor(X_OFFSET+PLAYFIELD_W+6,10);display.print("NEXT");display.setCursor(X_OFFSET+PLAYFIELD_W+6,40);display.print("LEVEL");display.setCursor(X_OFFSET+PLAYFIELD_W+6,50);display.print(level);for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(pieces[nextPiece][0][y][x])display.fillRect(X_OFFSET+PLAYFIELD_W+12+x*BLOCK_SIZE,20+y*BLOCK_SIZE,BLOCK_SIZE-1,BLOCK_SIZE-1,SSD1306_WHITE);}
void drawGame(){display.clearDisplay();drawSideBars();for(int y=0;y<GRID_H;y++)for(int x=0;x<GRID_W;x++)if(grid[y][x])display.fillRect(X_OFFSET+x*BLOCK_SIZE,y*BLOCK_SIZE,BLOCK_SIZE-1,BLOCK_SIZE-1,SSD1306_WHITE);for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(pieces[piece][rotation][y][x])display.fillRect(X_OFFSET+(pieceX+x)*BLOCK_SIZE,(pieceY+y)*BLOCK_SIZE,BLOCK_SIZE-1,BLOCK_SIZE-1,SSD1306_WHITE);display.display();}
void drawStartScreen(){display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(45,10);display.print("TETRIS");display.setCursor(0,25);display.print("HIGH SCORE: ");display.print(highScore);display.setCursor(0,40);display.print("PRESS ANY BUTTON TO  START");display.display();}
void drawGameOverScreen(){display.clearDisplay();display.setTextSize(1);display.setTextColor(SSD1306_WHITE);display.setCursor(35,10);display.print("GAME OVER");display.setCursor(0,25);display.print("SCORE: ");display.print(score);display.setCursor(0,40);display.print("PRESS ANY BUTTON TO  RESTART");display.display();}

void setup(){
  pinMode(BTN_LEFT,INPUT_PULLUP);pinMode(BTN_RIGHT,INPUT_PULLUP);pinMode(BTN_ROTATE,INPUT_PULLUP);
  Wire.begin(21,20);if(!display.begin(SSD1306_SWITCHCAPVCC,OLED_ADDR))while(true);
  prefs.begin("tetris", false); highScore=prefs.getInt("highscore",0);
  randomSeed(esp_random());
  shuffleBag();nextPiece=drawBagPiece();shuffleBag();nextPiece=drawBagPiece();spawnPiece();
}

void loop(){
  if(!gameStarted){drawStartScreen();if(!digitalRead(BTN_LEFT)||!digitalRead(BTN_RIGHT)||!digitalRead(BTN_ROTATE)){gameStarted=true;gameOver=false;score=0;linesCleared=0;level=1;for(int y=0;y<GRID_H;y++)for(int x=0;x<GRID_W;x++)grid[y][x]=0;shuffleBag();nextPiece=drawBagPiece();spawnPiece();delay(300);}return;}
  if(gameOver){drawGameOverScreen();if(!digitalRead(BTN_LEFT)||!digitalRead(BTN_RIGHT)||!digitalRead(BTN_ROTATE)){gameOver=false;score=0;linesCleared=0;level=1;for(int y=0;y<GRID_H;y++)for(int x=0;x<GRID_W;x++)grid[y][x]=0;shuffleBag();nextPiece=drawBagPiece();spawnPiece();delay(300);}return;}
  if(!digitalRead(BTN_LEFT)){if(!collision(pieceX-1,pieceY,rotation))pieceX--;delay(150);}
  if(!digitalRead(BTN_RIGHT)){if(!collision(pieceX+1,pieceY,rotation))pieceX++;delay(150);}
  if(!digitalRead(BTN_ROTATE)){int newRot=(rotation+1)%4;if(!collision(pieceX,pieceY,newRot))rotation=newRot;delay(200);}
  if(millis()-lastDrop>DROP_DELAY-((level-1)*20)){if(!collision(pieceX,pieceY+1,rotation))pieceY++;else lockPiece();lastDrop=millis();}
  drawGame();
}