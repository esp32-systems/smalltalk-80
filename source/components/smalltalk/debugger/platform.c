// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      platform.c
//      Purpose :   The debugger : its screen, on the board and in the runtime.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The grid is drawn on the display's frame buffer (display_module.h), which both the board and the runtime have : twice size
//      across and three times down, in the middle. When it goes, all of Smalltalk's display is drawn again. Only the cells that
//      change are drawn.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "smalltalk_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define SCALE_X         (2)                                                         // Font pixels, as display pixels
#define SCALE_Y         (3)
#define AREA_WIDTH      (GRID_WIDTH * CELL_WIDTH * SCALE_X)                         // The grid, on the display.
#define AREA_HEIGHT     (GRID_HEIGHT * CELL_HEIGHT * SCALE_Y)
#define X_ORIGIN        ((DSP_WIDTH - AREA_WIDTH) / 2)
#define Y_ORIGIN        ((DSP_HEIGHT - AREA_HEIGHT) / 2)

static bool onDisplay = false;                                                      // The grid is drawn on the display.
static DBGCELL painted[GRID_HEIGHT][GRID_WIDTH];                                    // What is drawn there.
static uint8_t colourBytes[DBG_COLOURS][3];                                         // Colours, as the frame buffer's bytes.

/**
 * @brief      Set up the colours.
 */
void DBGPlatformStart(void) {
    for (int i = 0;i < DBG_COLOURS;i++) {                                           // 0xRGB -> blue, green, red bytes.
        int c = dbgColours[i];
        colourBytes[i][0] = (c & 15) * 17;
        colourBytes[i][1] = ((c >> 4) & 15) * 17;
        colourBytes[i][2] = ((c >> 8) & 15) * 17;
    }
}

/**
 * @brief      Fill a rectangle of the frame buffer with a colour.
 */
static void _Fill(uint8_t *fb,int x,int y,int w,int h,int colour) {
    const uint8_t *c = colourBytes[colour];
    for (int j = 0;j < h;j++) {
        uint8_t *p = fb + (y + j) * DSP_STRIDE + x * DSP_BYTES_PER_PIXEL;
        for (int i = 0;i < w;i++) {
            *p++ = c[0];*p++ = c[1];*p++ = c[2];
        }
    }
}

/**
 * @brief      Draw a row of the grid on the frame buffer.
 */
static void _DrawRow(uint8_t *fb,int row) {
    int y = Y_ORIGIN + row * CELL_HEIGHT * SCALE_Y;
    _Fill(fb,X_ORIGIN,y,AREA_WIDTH,CELL_HEIGHT * SCALE_Y,DBG_BACKGROUND);
    for (int col = 0;col < GRID_WIDTH;col++) {
        DBGCELL *cell = &dbgGrid[row][col];
        int x = X_ORIGIN + col * CELL_WIDTH * SCALE_X;
        if ((cell->colours & 15) != DBG_BACKGROUND) _Fill(fb,x,y,CELL_WIDTH * SCALE_X,CELL_HEIGHT * SCALE_Y,cell->colours & 15);
        const uint8_t *glyph = commonFont + (cell->character - 0x20) * 5;
        for (int column = 0;column < 5;column++) {                                  // Each column, runs of set pixels.
            uint8_t bits = glyph[column];
            for (int line = 0;line < 7;) {
                if ((bits & (1 << line)) == 0) { line++;continue; }
                int start = line;
                while (line < 7 && (bits & (1 << line)) != 0) line++;
                _Fill(fb,x + column * SCALE_X,y + start * SCALE_Y,SCALE_X,(line - start) * SCALE_Y,cell->colours >> 4);
            }
        }
    }
}

/**
 * @brief      Show the grid on the display if the debugger is showing (drawing the rows
 *             that have changed), or Smalltalk's if it is not.
 */
void DBGPlatformShow(void) {
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    if (!dbg.showing) {                                                             // Gone
        if (onDisplay) {
            _Fill(fb,X_ORIGIN,Y_ORIGIN,AREA_WIDTH,AREA_HEIGHT,DBG_BLACK);
            DSPFlush(Y_ORIGIN,AREA_HEIGHT);
            onDisplay = false;
            STDrawAll();
        }
        return;
    }
    bool all = !onDisplay;
    onDisplay = true;
    int first = -1,last = -1;
    for (int row = 0;row < GRID_HEIGHT;row++) {
        bool changed = all || memcmp(painted[row],dbgGrid[row],sizeof(painted[row])) != 0;
        if (changed) {
            _DrawRow(fb,row);
            memcpy(painted[row],dbgGrid[row],sizeof(painted[row]));
            if (first < 0) first = row;
            last = row;
        }
    }
    if (first >= 0) {
        DSPFlush(Y_ORIGIN + first * CELL_HEIGHT * SCALE_Y,(last - first + 1) * CELL_HEIGHT * SCALE_Y);
    }
}
