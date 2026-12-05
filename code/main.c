#include <stdio.h>
#include <input.h>
#include <arch/zx.h>
#include <intrinsic.h>
#include <stdlib.h>

/*
 * Pre-processor symbols
 */
#define SCREEN_RAM 0x4000
#define ATTRUBUTE_RAM 0x5800
// Also used as a proxy for (BALL_MIN_LIMIT_Y * level) - 1
#define WALL_ROW_HEIGHT 0x08
#define BOTTOM_OF_WALL 0xa0
#define BALL_MIN_LIMIT_X 0x01
#define BALL_MAX_LIMIT_X 0xf7
#define BALL_MAX_LIMIT_Y 0xb7
#define SPRITE_WIDTH 0x08
#define BALL_HEIGHT 0x08
#define BAT_HEIGHT 0x08
#define BALL_POSITION_Y_START 0x72
#define BALL_POSITION_X_START 0x80
#define BAT_POSITION_X 0x80
#define BAT_POSITION_Y 0xbf
#define CAPS_SHIFT 0x8000
#define ROM_FONT 0x3d00
#define BLACK 0x00
#define BLUE 0x01
#define RED 0x02
#define PURPLE 0x03
#define GREEN 0x04
#define CYAN 0x05
#define YELLOW 0x06
#define WHITE 0x07

/*
 * Global variables
 */
unsigned char sprite_shift;
unsigned char sprite_height;
unsigned char sprite_width;
unsigned char ball_sprite[8];
unsigned char bat_sprite_large[8][6];
unsigned char bat_sprite_medium[8][5];
unsigned char bat_sprite_small[8][4];
unsigned char *current_bat;
unsigned char batWidth = 6;
unsigned char blank_ball_sprite[8];
unsigned char blank_bat_sprite[8][6];
unsigned char level;
unsigned char levelAttribute[20];
unsigned char currentLevel;
signed char lives;
unsigned short score;
unsigned short highScore;
unsigned char _char[32];
unsigned long frame_counter;
unsigned short screen_addr;
unsigned short* sprite_pointer;
unsigned short ball_screen_position;
unsigned short bat_screen_position;
unsigned short pitch;
unsigned short duration;
unsigned char residual;
unsigned char new_residual;
unsigned char current_source;

/*
 * Forward declarations
 */
int main(void);
void titleScreen(void);
void resetGameLevel(void);
void printChar(unsigned char x, unsigned char y, unsigned char ch);
void printAt(unsigned char x, unsigned char y, unsigned char *str);
void putNumber(unsigned char *dest, unsigned int value, unsigned char width);
void gameStatusUpdate(void);
signed char gamePump(void);
unsigned short setPoint(unsigned char x, unsigned char y, unsigned char h);
void addAttributeRow(void);
void setSpriteParametersAndDraw(unsigned short addr, unsigned short *spr, unsigned char shift, unsigned char height, unsigned char width);
void drawSprite(void);
void beep(void);
void setGraphics(void);
void reduceBatWitdth(void);
void initialiseVars(void);

/**
 * Main entry into the game.
 *
 * @param void
 * @author Shaun B
 * @return int
 * @todo split out logic, add in controls, add beeps when ball is at bounds, add title screen
 */
int main(void)
{
    intrinsic_ei();
    zx_cls(PAPER_BLACK | INK_WHITE);
    initialiseVars();
    titleScreen();
    return 0;
}

/**
 * Sets the title screen - still just sandboxing it
 * will further separate out the concerns later
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void titleScreen(void)
{
    zx_border(BLACK);
    unsigned char key = in_inkey();
    while (!key)
    {
        key = in_inkey();
    }
    resetGameLevel();
    if (gamePump() == -1)
    {
        titleScreen();
    }
}

/**
 * Re-initialises some global vars and resets the score, level
 * and number of lives
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void resetGameLevel(void)
{
    zx_cls(PAPER_BLACK | INK_WHITE);
    zx_border(GREEN);

    lives = 8;
    score = 0;
    gameStatusUpdate();

    sprite_shift = 0;
    screen_addr = SCREEN_RAM;

    sprite_pointer = ball_sprite;
    ball_screen_position = SCREEN_RAM;
    bat_screen_position = SCREEN_RAM;

    // Set up for the player row at the bottom of the screen
    currentLevel = (8 * GREEN) + BLACK;
    level = 23;
    addAttributeRow();

    level = 0;
    currentLevel = levelAttribute[level];
    addAttributeRow();
}

void printChar(unsigned char x, unsigned char y, unsigned char ch)
{
    unsigned char *font = (unsigned char *)(ROM_FONT + (ch - 32) * 8);
    unsigned short addr = SCREEN_RAM + ((y & 0x18) << 8) + ((y & 7) << 5) + x;
    unsigned char *attr = (unsigned char *)(ATTRUBUTE_RAM + y * 32 + x);

    *attr = 0x47;

    for (unsigned char i = 0; i < 8; i++)
    {
        *((unsigned char *)addr) = font[i];
        addr += 256;
    }
}

void printAt(unsigned char x, unsigned char y, unsigned char *str)
{
    while (*str)
    {
        printChar(x++, y, *str++);
    }
}

void putNumber(unsigned char *dest, unsigned int value, unsigned char width)
{
    dest += width - 1;

    for (unsigned char i = 0; i < width; i++)
    {
        *dest-- = (value % 10) + '0';
        value /= 10;
    }
}

void gameStatusUpdate(void)
{
    putNumber(&_char[7], score, 3);
    putNumber(&_char[24], lives, 1);

    printAt(0, 0, _char);
}

/**
 * The main game logic
 *
 * @param void
 * @author Shaun B
 * @return signed char
 */
signed char gamePump(void)
{
    // Used for last copies for ball positions
    unsigned char batPositionX = BAT_POSITION_X;
    unsigned char batPositionY = BAT_POSITION_Y;
    current_bat = &bat_sprite_large[0][0];

    // Used for last copy of bat position
    unsigned char _batPositionX = 0;

    // When moving to the left or right by two pixels, there is occasional
    // garbage to clear, so it will draw a blank sprite to the left or right
    // of the bat based on if either of these are set to 1. Both should not
    // require setting; either clear left and not right, or clear right and
    // not left.
    unsigned char clearBatLeft = 0;
    unsigned char clearBatRight = 0;

    signed char ballPositionXDirection = 1;
    signed char ballPositionYDirection = 1;

    unsigned char ballPositionX = rand() % BALL_POSITION_X_START;
    unsigned char ballPositionY = (BALL_POSITION_Y_START + (WALL_ROW_HEIGHT * level) - 1) + 8;
    batWidth = 6;

    unsigned char _ballPositionX = 0;
    unsigned char _ballPositionY = 0;

    intrinsic_halt();
    frame_counter = 1;
    unsigned char ballSpeed = 9;
    signed char ballDirectionX = 0;
    signed char ballDirectionY = 0;

    while(lives)
    {
        if (frame_counter % ballSpeed == 1 || ballSpeed == 1)
        {
            ballPositionX += ballPositionXDirection;
            ballPositionY += ballPositionYDirection;

            if (ballPositionX < BALL_MIN_LIMIT_X || ballPositionX > BALL_MAX_LIMIT_X)
            {
                switch (ballPositionXDirection)
                {
                    case -2:
                    case -3:
                    case -4:
                        ballPositionX = 0;
                        break;
                    case 2:
                    case 3:
                    case 4:
                        ballPositionX = 0xf8;
                        break;
                    default:
                        break;
                }
                ballPositionXDirection = -ballPositionXDirection;
            }

            if (ballPositionY <  ((16 + (WALL_ROW_HEIGHT * level)) - 1) || ballPositionY > BALL_MAX_LIMIT_Y)
            {
                switch (ballPositionYDirection)
                {
                    case -2:
                    case -3:
                    case -4:
                        ballPositionY = ((16 + (WALL_ROW_HEIGHT * level)) - 1);
                        break;
                    case 2:
                    case 3:
                    case 4:
                        ballPositionY = BALL_MAX_LIMIT_Y;
                        break;
                    default:
                        break;
                }
                ballPositionYDirection = -ballPositionYDirection;
            }

            if (ballPositionY >= BALL_MAX_LIMIT_Y)
            {
                ballPositionYDirection = -ballPositionYDirection;
                if (ballPositionX < batPositionX - 0x08 || ballPositionX > batPositionX + 0x20)
                {
                    lives--;
                }
                else
                {
                    score++;
                    level += ((score % 12) == 0);
                    switch (score)
                    {
                        case 1:
                            ballSpeed--;
                            ballSpeed--;
                            ballSpeed--;
                            level++;
                            break;
                        case 2:
                            current_bat = &blank_bat_sprite[0][0];
                            setSpriteParametersAndDraw(bat_screen_position, current_bat, batPositionX & 7, BAT_HEIGHT, batWidth);
                            batWidth--;
                            current_bat = &bat_sprite_medium[0][0];
                        case 4:
                        case 6:
                            ballSpeed--;
                            level++;
                            break;
                        case 3:
                            ballSpeed--;
                            break;
                        case 5:
                            level++;
                            break;
                        case 8:
                            level++;
                            current_bat = &blank_bat_sprite[0][0];
                            setSpriteParametersAndDraw(bat_screen_position, current_bat, batPositionX & 7, BAT_HEIGHT, batWidth);
                            batWidth--;
                            current_bat = &bat_sprite_small[0][0];
                            break;
                        case 14:
                        case 18:
                        case 27:
                        case 32:
                            ballDirectionX = ballPositionXDirection;
                            ballDirectionY = ballPositionYDirection;
                            if (ballDirectionX < 0)
                            {
                                ballPositionXDirection--;
                            }
                            else if (ballDirectionX > 0)
                            {
                                ballPositionXDirection++;
                            }
                            if (ballDirectionY < 0)
                            {
                                ballPositionYDirection--;
                            }
                            else if (ballDirectionY > 0)
                            {
                                ballPositionYDirection =- ballPositionYDirection;
                                ballPositionYDirection--;
                            }
                            ballDirectionY = -ballPositionYDirection;

                            level++;
                            break;
                        default:
                            break;
                    }
                }
                gameStatusUpdate();
                currentLevel = levelAttribute[level];
                addAttributeRow();
            }
        }

        ball_screen_position = setPoint(ballPositionX, ballPositionY, BALL_HEIGHT);

        if (in_inkey() != 0)
        {
            if (in_key_pressed(IN_KEY_SCANCODE_o | CAPS_SHIFT) || in_key_pressed(IN_KEY_SCANCODE_z | CAPS_SHIFT))
            {
                if (batPositionX > 2)
                {
                    batPositionX--;
                    batPositionX--;
                }
            }
            else if (in_key_pressed(IN_KEY_SCANCODE_o) || in_key_pressed(IN_KEY_SCANCODE_z))
            {
                if (batPositionX > 1)
                {
                    batPositionX--;
                }
            }

            if (in_key_pressed(IN_KEY_SCANCODE_p | CAPS_SHIFT) || in_key_pressed(IN_KEY_SCANCODE_x | CAPS_SHIFT))
            {
                if (batPositionX < (254 - (batWidth * 8)))
                {
                    batPositionX++;
                    batPositionX++;
                }
            }
            else if (in_key_pressed(IN_KEY_SCANCODE_p) || in_key_pressed(IN_KEY_SCANCODE_x))
            {
                if (batPositionX < (255 - (batWidth * 8)))
                {
                    batPositionX++;
                }
            }
        }

        bat_screen_position  = setPoint(batPositionX, batPositionY, BAT_HEIGHT);
        unsigned char shift  = batPositionX & 7; // Set 0 for char movement; 7 for pixel movement

        // Wait for vblank
        intrinsic_halt();
        frame_counter++;

        // Draw ball (if ball has moved)
        if (ballPositionX != _ballPositionX || ballPositionY != _ballPositionY)
        {
            if (abs(ballPositionXDirection) > 1)
            {
                setSpriteParametersAndDraw(setPoint(_ballPositionX, _ballPositionY, BALL_HEIGHT), blank_ball_sprite, _ballPositionX & 7, BALL_HEIGHT, 1);
            }
            setSpriteParametersAndDraw(ball_screen_position, ball_sprite, ballPositionX & 7, BALL_HEIGHT, 1);
        }
        _ballPositionX = ballPositionX;
        _ballPositionY = ballPositionY;

        // Draw the four bat segments (if bat has moved) or if ball is potentially hitting the bat
        if (batPositionX != _batPositionX || ballPositionY >= BAT_POSITION_Y - 0x08)
        {
            setSpriteParametersAndDraw(bat_screen_position, current_bat, shift, BAT_HEIGHT, batWidth);
        }
        _batPositionX = batPositionX;
    }
    return -1;
}

/**
 * Sets point for sprite, drawing from the bottom of a 16-byte sprite upwards
 * If height is zero, assumes height of 16 scan lines, else the sprite is the
 * height of h scan lines
 *
 * @param unsigned char x - the x position
 * @param unsigned char y - the y position
 * @param unsigned char h - the height of the char | zero means default height of 16
 * @return short
 * @author Shaun B
 */
unsigned short setPoint(unsigned char x, unsigned char y, unsigned char h)
{
    unsigned char px = x;
    unsigned char py = y;
    unsigned char height = h;
    if (py > 191)
    {
        py = 191;
    }
    if (!height)
    {
        if (py >= 15)
        {
            sprite_height = 16;
        }
        else
        {
            sprite_height = py + 1;
        }
    }
    else
    {
        if (y >= h)
        {
            sprite_height = height;
        }
        else
        {
            sprite_height = height + 1;
        }
    }
    zx_border(4);

    return 0x4000 + ((py & 0x07) << 8) + ((py & 0x38) << 2) + ((py & 0xc0) << 5) + (px >> 3);
}

/**
 * Adds a row of attributes to the screen so that the play area
 * becomes smaller
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void addAttributeRow(void)
{
    __asm
        ld c, 0x00
        ld a, (_level)
        ld l, a
        ld h, 0x00
        add hl, hl
        add hl, hl
        add hl, hl
        add hl, hl
        add hl, hl
        ld de, ATTRUBUTE_RAM
        add hl, de
        ld a, (_currentLevel)
        ld b, 0x20
attr_fill_loop:
        ld (hl), a
        inc hl
        djnz attr_fill_loop
    __endasm;
}

/**
 * Sets globals just in time before each sprite is drawn to the screen
 *
 * @param unsigned short addr - the screen address for the sprite
 * @param unsigned short spr - the sprite pointer
 * @param unsigned char shift - the x shifted
 * @param unsigned char height - the height of the sprite
 * @author Shaun B
 * @return void
 */
void setSpriteParametersAndDraw(unsigned short addr, unsigned short *spr, unsigned char shift, unsigned char height, unsigned char width)
{
    screen_addr = addr;
    sprite_pointer = spr;
    sprite_shift = shift;
    sprite_height = height;
    sprite_width = width;
    drawSprite();
}

/**
 * Draw sprite one byte across and h scan lines high (set by sprite_height global)
 *
 * @param void
 * @author Shaun B
 * @return void
 */
unsigned char residual;
unsigned char new_residual;
unsigned char current_source;
void drawSprite(void)
{
    __asm
        ld hl, (_screen_addr)
        ld de, (_sprite_pointer)
        ld a, (_sprite_height)
        ld b, a                   ; b = lines left

line_loop:
        push bc                   ; save line counter
        push hl                   ; save start address of this scan-line

        ld a, (_sprite_shift)
        or a
        jr z, noshift_line

        ; shifted case
        xor a
        ld (residual), a          ; residual = 0 at start of line

        ld a, (_sprite_width)
        ld b, a                   ; B = bytes left on this line

byte_loop:
        push bc                   ; save byte counter

        ; load source byte
        ld a, (de)
        inc de
        ld (current_source), a

        ; shift it _sprite_shift times A >> shift, C new residual
        ld a, (_sprite_shift)
        ld b, a
        ld a, (current_source)
        ld c, 0

shift_inner:
        srl a
        rr c
        djnz shift_inner

        ; A source >> shift, C new residual
        ld (new_residual), a      ; temporarily keep shifted value
        ld a, c
        ld (residual_save), a     ; we'll need the new residual in a moment
                                  ; (or just leave it in C if you prefer)

        ; output = old residual or shifted
        ld a, (residual)
        ld c, a
        ld a, (new_residual)
        or c
        ld (hl), a
        inc l

        ; residual new residual for next byte
        ld a, (residual_save)     ; the value we saved from C
        ld (residual), a

        pop bc                    ; restore byte counter
        djnz byte_loop

        ; write final residual (the extra byte)
        ld a, (residual)
        ld (hl), a
        ; (no need to inc l — we're done with the line)

        jr line_advance

noshift_line:
        ; straight copy
        ld a, (_sprite_width)
        ld b, a

copy_loop:
        ld a, (de)
        inc de
        ld (hl), a
        inc l
        djnz copy_loop

line_advance:
        pop hl                    ; restore start-of-line screen address

        ; move HL up one scan-line (Spectrum non-linear layout)
        ld a, h
        dec h
        and 0x07
        jr nz, same_zone

        ld a, l
        sub 0x20
        ld l, a
        jr c, same_zone

        ld a, h
        add a, 0x08
        ld h, a

same_zone:
        pop bc                    ; restore line counter
        djnz line_loop
        ret

; temporaries (place them in a data section or just let the assembler put them here)
residual:       defb 0
new_residual:   defb 0
current_source: defb 0
residual_save:  defb 0
    __endasm;
}

/**
 * Beep routine; set global pitch and duration as follows:
 *   pitch -> lower value is higher pitch
 *   duration -> lower value is shorter beep
 *
 * @param void
 * @return void
 * @author Ped7g
 */
void beep(void)
{
    __asm
        di
        ld a, (0x5c48)              ; border colour in a
        rra
        rra
        rra
        and 0x07
        ld c,a                      ; c -> permanent border colour

        ld hl, (_duration)          ; duration
        ld de, (_pitch)             ; Pitch

beep_loop:
        ld a, c
        xor 0x10                    ; toggle speaker
        out (0xfe), a
        ld c, a                     ; keep the new speaker state + border

        push de
delay:
        dec de
        ld a, d
        or e
        jr nz,delay
        pop de

        dec hl
        ld a, h
        or l
        jr nz, beep_loop
        ei
    __endasm;
}

/**
 * Sets the graphics memory
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void setGraphics(void)
{
    ball_sprite[0] = 0b00000000;
    ball_sprite[1] = 0b00011000;
    ball_sprite[2] = 0b00111100;
    ball_sprite[3] = 0b01111110;
    ball_sprite[4] = 0b01111110;
    ball_sprite[5] = 0b00111100;
    ball_sprite[6] = 0b00011000;
    ball_sprite[7] = 0b00000000;

    // Large sprite
    bat_sprite_large[0][0] = 0b00011111;
    bat_sprite_large[1][0] = 0b00110100;
    bat_sprite_large[2][0] = 0b00101000;
    bat_sprite_large[3][0] = 0b00101000;
    bat_sprite_large[4][0] = 0b00101000;
    bat_sprite_large[5][0] = 0b00101000;
    bat_sprite_large[6][0] = 0b00110100;
    bat_sprite_large[7][0] = 0b00011111;

    bat_sprite_large[0][1] = 0b11111111;
    bat_sprite_large[1][1] = 0b00000000;
    bat_sprite_large[2][1] = 0b00000000;
    bat_sprite_large[3][1] = 0b00000000;
    bat_sprite_large[4][1] = 0b00000000;
    bat_sprite_large[5][1] = 0b00000000;
    bat_sprite_large[6][1] = 0b00000000;
    bat_sprite_large[7][1] = 0b11111111;

    bat_sprite_large[0][2] = 0b11111111;
    bat_sprite_large[1][2] = 0b00000000;
    bat_sprite_large[2][2] = 0b00000000;
    bat_sprite_large[3][2] = 0b00000000;
    bat_sprite_large[4][2] = 0b00000000;
    bat_sprite_large[5][2] = 0b00000000;
    bat_sprite_large[6][2] = 0b00000000;
    bat_sprite_large[7][2] = 0b11111111;

    bat_sprite_large[0][3] = 0b11111111;
    bat_sprite_large[1][3] = 0b00000000;
    bat_sprite_large[2][3] = 0b00000000;
    bat_sprite_large[3][3] = 0b00000000;
    bat_sprite_large[4][3] = 0b00000000;
    bat_sprite_large[5][3] = 0b00000000;
    bat_sprite_large[6][3] = 0b00000000;
    bat_sprite_large[7][3] = 0b11111111;

    bat_sprite_large[0][4] = 0b11111111;
    bat_sprite_large[1][4] = 0b00000000;
    bat_sprite_large[2][4] = 0b00000000;
    bat_sprite_large[3][4] = 0b00000000;
    bat_sprite_large[4][4] = 0b00000000;
    bat_sprite_large[5][4] = 0b00000000;
    bat_sprite_large[6][4] = 0b00000000;
    bat_sprite_large[7][4] = 0b11111111;

    bat_sprite_large[0][5] = 0b11111000;
    bat_sprite_large[1][5] = 0b00101100;
    bat_sprite_large[2][5] = 0b00010100;
    bat_sprite_large[3][5] = 0b00010100;
    bat_sprite_large[4][5] = 0b00010100;
    bat_sprite_large[5][5] = 0b00010100;
    bat_sprite_large[6][5] = 0b00101100;
    bat_sprite_large[7][5] = 0b11111000;

    // Med sprite
    bat_sprite_medium[0][0] = 0b00011111;
    bat_sprite_medium[1][0] = 0b00110100;
    bat_sprite_medium[2][0] = 0b00101000;
    bat_sprite_medium[3][0] = 0b00101000;
    bat_sprite_medium[4][0] = 0b00101000;
    bat_sprite_medium[5][0] = 0b00101000;
    bat_sprite_medium[6][0] = 0b00110100;
    bat_sprite_medium[7][0] = 0b00011111;

    bat_sprite_medium[0][1] = 0b11111111;
    bat_sprite_medium[1][1] = 0b00000000;
    bat_sprite_medium[2][1] = 0b00000000;
    bat_sprite_medium[3][1] = 0b00000000;
    bat_sprite_medium[4][1] = 0b00000000;
    bat_sprite_medium[5][1] = 0b00000000;
    bat_sprite_medium[6][1] = 0b00000000;
    bat_sprite_medium[7][1] = 0b11111111;

    bat_sprite_medium[0][2] = 0b11111111;
    bat_sprite_medium[1][2] = 0b00000000;
    bat_sprite_medium[2][2] = 0b00000000;
    bat_sprite_medium[3][2] = 0b00000000;
    bat_sprite_medium[4][2] = 0b00000000;
    bat_sprite_medium[5][2] = 0b00000000;
    bat_sprite_medium[6][2] = 0b00000000;
    bat_sprite_medium[7][2] = 0b11111111;

    bat_sprite_medium[0][3] = 0b11111111;
    bat_sprite_medium[1][3] = 0b00000000;
    bat_sprite_medium[2][3] = 0b00000000;
    bat_sprite_medium[3][3] = 0b00000000;
    bat_sprite_medium[4][3] = 0b00000000;
    bat_sprite_medium[5][3] = 0b00000000;
    bat_sprite_medium[6][3] = 0b00000000;
    bat_sprite_medium[7][3] = 0b11111111;

    bat_sprite_medium[0][4] = 0b11111000;
    bat_sprite_medium[1][4] = 0b00101100;
    bat_sprite_medium[2][4] = 0b00010100;
    bat_sprite_medium[3][4] = 0b00010100;
    bat_sprite_medium[4][4] = 0b00010100;
    bat_sprite_medium[5][4] = 0b00010100;
    bat_sprite_medium[6][4] = 0b00101100;
    bat_sprite_medium[7][4] = 0b11111000;

    // Small
    bat_sprite_small[0][0] = 0b00011111;
    bat_sprite_small[1][0] = 0b00110100;
    bat_sprite_small[2][0] = 0b00101000;
    bat_sprite_small[3][0] = 0b00101000;
    bat_sprite_small[4][0] = 0b00101000;
    bat_sprite_small[5][0] = 0b00101000;
    bat_sprite_small[6][0] = 0b00110100;
    bat_sprite_small[7][0] = 0b00011111;

    bat_sprite_small[0][1] = 0b11111111;
    bat_sprite_small[1][1] = 0b00000000;
    bat_sprite_small[2][1] = 0b00000000;
    bat_sprite_small[3][1] = 0b00000000;
    bat_sprite_small[4][1] = 0b00000000;
    bat_sprite_small[5][1] = 0b00000000;
    bat_sprite_small[6][1] = 0b00000000;
    bat_sprite_small[7][1] = 0b11111111;

    bat_sprite_small[0][2] = 0b11111111;
    bat_sprite_small[1][2] = 0b00000000;
    bat_sprite_small[2][2] = 0b00000000;
    bat_sprite_small[3][2] = 0b00000000;
    bat_sprite_small[4][2] = 0b00000000;
    bat_sprite_small[5][2] = 0b00000000;
    bat_sprite_small[6][2] = 0b00000000;
    bat_sprite_small[7][2] = 0b11111111;

    bat_sprite_small[0][3] = 0b11111000;
    bat_sprite_small[1][3] = 0b00101100;
    bat_sprite_small[2][3] = 0b00010100;
    bat_sprite_small[3][3] = 0b00010100;
    bat_sprite_small[4][3] = 0b00010100;
    bat_sprite_small[5][3] = 0b00010100;
    bat_sprite_small[6][3] = 0b00101100;
    bat_sprite_small[7][3] = 0b11111000;

    for (char i = 0; i < 8; i++)
    {
        blank_ball_sprite[i] = 0b00000000;

        for (char j = 0; j < 6; j++)
        {
            blank_bat_sprite[i][j] = 0b00000000;
        }
    }
}

void reduceBatWitdth(void)
{
}

/**
 * Some initialisation of the global variables before use
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void initialiseVars(void)
{
    sprite_shift = 0;
    sprite_height = 16;
    setGraphics();
    screen_addr = SCREEN_RAM;
    level = 0;
    lives = 8;
    score = 0;
    highScore = 0;
    frame_counter = 0;

    _char[0] = 'S';
    _char[1] = 'c';
    _char[2] = 'o';
    _char[3] = 'r';
    _char[4] = 'e';
    _char[5] = ':';
    _char[6] = ' ';
    _char[7] = '0';
    _char[8] = '0';
    _char[9] = '0';
    _char[10] = '0';
    _char[11] = ' ';
    _char[12] = ' ';
    _char[13] = ' ';
    _char[14] = ' ';
    _char[15] = ' ';
    _char[16] = ' ';
    _char[17] = 'L';
    _char[18] = 'i';
    _char[19] = 'v';
    _char[20] = 'e';
    _char[21] = 's';
    _char[22] = ':';
    _char[23] = ' ';
    _char[24] = '0';
    for(unsigned char i=25; i< 32; i++)
    {
        _char[i] = 0;
    }
    sprite_pointer = ball_sprite;
    ball_screen_position = SCREEN_RAM;
    bat_screen_position = SCREEN_RAM;
    pitch = 0;
    duration = 0;

    unsigned char paper = BLACK;
    for(char i = 0; i < 20; i++)
    {
        levelAttribute[i] = (8 * (paper % 8)) + WHITE;
        paper++;
    }
    currentLevel = levelAttribute[level];
}
