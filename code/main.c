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
// Also used as a proxy for BALL_MIN_LIMIT_Y
#define TOP_OF_WALL 0x08
#define BOTTOM_OF_WALL 0x90
#define BALL_MIN_LIMIT_X 0x01
#define BALL_MAX_LIMIT_X 0xf7
#define BALL_MAX_LIMIT_Y 0xb7
#define SPRITE_WIDTH 0x08
#define BALL_HEIGHT 0x08
#define BAT_HEIGHT 0x08
#define BALL_POSITION_Y_START 0x20
#define BALL_POSITION_X_START 0x80
#define BAT_POSITION_X 0x00
#define BAT_POSITION_Y 0xbf

/*
 * Global variables
 */
unsigned char sprite_shift;
unsigned char sprite_height;
unsigned char sprite_width;
unsigned char ball_sprite[8];
unsigned char bat_sprite[4][8];
unsigned char blank_sprite[8];
unsigned char level;
signed char lives;
unsigned long frame_counter;
unsigned short screen_addr;
unsigned short* sprite_pointer;
unsigned short ball_screen_position;
unsigned short bat_screen_position;
unsigned short pitch;
unsigned short duration;

/*
 * Forward declarations
 */
int main(void);
unsigned short setPoint(unsigned char x, unsigned char y, unsigned char h);
void setSpriteParametersAndDraw(unsigned short addr, unsigned short *spr, unsigned char shift, unsigned char height);
void drawSprite(void);
extern void beep(void);
void setGraphics(void);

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
 * Sets the title screen
 *
 * @param void
 * @author Shaun B
 * @return void
 */
void titleScreen(void)
{
    zx_border(0);

    unsigned char ballPositionX = rand() % BALL_POSITION_X_START;
    unsigned char ballPositionY = BALL_POSITION_Y_START + 10;

    unsigned char batPositionX = BAT_POSITION_X;
    unsigned char batPositionY = BAT_POSITION_Y;
    unsigned char prevBatX = batPositionX;          // initialise properly

    signed char ballPositionXDirection = 1;
    signed char ballPositionYDirection = 1;

    while(1)
    {
        zx_border(5);
        frame_counter++;

        // --- Ball movement ---
        ballPositionX += ballPositionXDirection;
        ballPositionY += ballPositionYDirection;

        if (ballPositionX < BALL_MIN_LIMIT_X || ballPositionX > BALL_MAX_LIMIT_X)
            ballPositionXDirection = -ballPositionXDirection;
        if (ballPositionY < (TOP_OF_WALL * level) - 1 || ballPositionY > BALL_MAX_LIMIT_Y)
            ballPositionYDirection = -ballPositionYDirection;

        // --- Bat movement (slow for testing) ---
        if (frame_counter % 16 == 3 && batPositionX < 224)
        {
            zx_border(6);
            batPositionX++;
        }

        ball_screen_position = setPoint(ballPositionX, ballPositionY, BALL_HEIGHT);
        bat_screen_position  = setPoint(batPositionX, batPositionY, BAT_HEIGHT);
        unsigned char shift  = batPositionX & 7 | 0; // Set 0 for char movement; 7 for pixel movement

        // ============================================================
        // 3. Wait for vertical blank, then draw
        // ============================================================
        intrinsic_halt();
        unsigned char clearX = prevBatX;
        unsigned char clearShift = clearX & 7;
        unsigned char width = (clearShift == 0) ? 4 : 5;

        for (unsigned char col = 0; col < width; col++)
        {
            unsigned short addr = setPoint(clearX + (col * 8), batPositionY, BAT_HEIGHT);
            setSpriteParametersAndDraw(addr, blank_sprite, 0, BAT_HEIGHT);
        }

        // Draw ball
        setSpriteParametersAndDraw(ball_screen_position, ball_sprite,
                                   ballPositionX & 7, BALL_HEIGHT);

        // Draw the four bat segments
        setSpriteParametersAndDraw(bat_screen_position + 0, &bat_sprite[0][0], shift, BAT_HEIGHT);
        setSpriteParametersAndDraw(bat_screen_position + 1, &bat_sprite[1][0], shift, BAT_HEIGHT);
        setSpriteParametersAndDraw(bat_screen_position + 2, &bat_sprite[2][0], shift, BAT_HEIGHT);
        setSpriteParametersAndDraw(bat_screen_position + 3, &bat_sprite[3][0], shift, BAT_HEIGHT);

        // ============================================================
        // 4. Remember current position for next frame
        // ============================================================
        prevBatX = batPositionX;
    }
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
void drawSprite(void)
{
    __asm
        ld hl, (_screen_addr)     ; Screen address
        ld de, (_sprite_pointer)  ; Sprite data
        ld a, (_sprite_height)    ; Speite height (cropped near the top of screen)
        ld b, a                   ; Number of lines to draw

line_loop:
        push bc                   ; Line counter pushed
        push hl                   ; Screen address

        ld a, (_sprite_shift)
        or a
        jr z, no_shift

        ; shift !== 0
        ld a, (_sprite_width)
        ld b, a                   ; b is width
        ld c, 0x00                ; c is the residual bits

byte_s:
        push bc                   ; save count and residual
        ld a,(de)
        inc de
        ld b, (_sprite_shift)
        ld a, c
        or a

shift_loop:
        ld a, (_sprite_width)
        ld b, a

cpylp:
        lc a, (de)
        inc de
        ld (hl), a
        inc l
        djnz cpylp
        jr line_done

line_done:
        pop hl                    ; restores start address

no_shift:
        ld (hl), a                ; Write byte
        inc l
        ld a, c
        ld (hl), a                ; Write overflow bits
        dec l                     ; restore HL

        ; move up one scanline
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
        pop bc                      ; Reset line counter
        djnz draw_loop
residual:
        defb 0
new_residual:
        defb 0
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
    ball_sprite[00] = 0b00000000;
    ball_sprite[01] = 0b00011000;
    ball_sprite[02] = 0b00111100;
    ball_sprite[03] = 0b01111110;
    ball_sprite[04] = 0b01111110;
    ball_sprite[05] = 0b00111100;
    ball_sprite[06] = 0b00011000;
    ball_sprite[07] = 0b00000000;

    bat_sprite[0][00] = 0b00011111;
    bat_sprite[0][01] = 0b00101000;
    bat_sprite[0][02] = 0b01010000;
    bat_sprite[0][03] = 0b01010000;
    bat_sprite[0][04] = 0b01010000;
    bat_sprite[0][05] = 0b01010000;
    bat_sprite[0][06] = 0b00101000;
    bat_sprite[0][07] = 0b00011111;

    bat_sprite[1][00] = 0b11111111;
    bat_sprite[1][01] = 0b00000000;
    bat_sprite[1][02] = 0b00000000;
    bat_sprite[1][03] = 0b00000000;
    bat_sprite[1][04] = 0b00000000;
    bat_sprite[1][05] = 0b00000000;
    bat_sprite[1][06] = 0b00000000;
    bat_sprite[1][07] = 0b11111111;

    bat_sprite[2][00] = 0b11111111;
    bat_sprite[2][01] = 0b00000000;
    bat_sprite[2][02] = 0b00000000;
    bat_sprite[2][03] = 0b00000000;
    bat_sprite[2][04] = 0b00000000;
    bat_sprite[2][05] = 0b00000000;
    bat_sprite[2][06] = 0b00000000;
    bat_sprite[2][07] = 0b11111111;

    bat_sprite[3][00] = 0b11111000;
    bat_sprite[3][01] = 0b00010100;
    bat_sprite[3][02] = 0b00001010;
    bat_sprite[3][03] = 0b00001010;
    bat_sprite[3][04] = 0b00001010;
    bat_sprite[3][05] = 0b00001010;
    bat_sprite[3][06] = 0b00010100;
    bat_sprite[3][07] = 0b11111000;

    blank_sprite[00] = 0;
    blank_sprite[01] = 0;
    blank_sprite[02] = 0;
    blank_sprite[03] = 0;
    blank_sprite[04] = 0;
    blank_sprite[05] = 0;
    blank_sprite[06] = 0;
    blank_sprite[07] = 0;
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
    level = 1;
    lives = 8;
    frame_counter = 0;
    sprite_pointer = ball_sprite;
    ball_screen_position = SCREEN_RAM;
    bat_screen_position = SCREEN_RAM;
    pitch = 0;
    duration = 0;
}
