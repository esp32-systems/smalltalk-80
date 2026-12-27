// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      view.c
//      Purpose :   The debugger's screen, as a grid of characters.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//          Rows 0-13   Left, the bytecodes of the method chosen, the next one lit. Right, the contexts, the newest first
//          Rows 15-25  Left, the receiver, temporaries and stack. Right, an object's fields, or memory
//          Row 27      The keys, and the state of the machine
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "smalltalk_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define MIDDLE          (51)                                                        // Where the right half starts
#define LOWER           (15)
#define LOWER_LINES     (11)
#define MAX_CODES       (4096)

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
const uint16_t dbgColours[DBG_COLOURS] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00,0x000 };

static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    const int end = (col < MIDDLE && row < LOWER + LOWER_LINES + 1) ? MIDDLE : GRID_WIDTH - 1;
    row++;
    for (col++;*text != '\0' && col < end;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7E) c = '?';
        dbgGrid[row][col].character = c;
        dbgGrid[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      The bytecode after or before one, or the same if there isn't one.
 */
int DBGNextCode(uint32_t context,int from,int by) {
    char text[8];
    int last = from,first = -1;
    for (int at = -1,n = 0,next;n < MAX_CODES && (next = STDisassemble(context,at,text,sizeof(text))) != 0;at = next,n++) {
        const int here = STDisassembleAt();
        if (first < 0) first = last = here;
        if (here == from) return (by < 0) ? last : (STDisassemble(context,next,text,sizeof(text)) != 0) ? next : from;
        last = here;
    }
    return (first < 0) ? from : first;
}

static void _Code(uint32_t context) {
    static int offsets[CODE_LINES];                                                 // The last few, so that it is a little way down
    const uint32_t method = STContextMethod(context);
    const int pc = STContextPC(context);
    char text[80],line[120];
    int start = -1,count = 0;
    for (int at = -1,n = 0,next;n < MAX_CODES && (next = STDisassemble(context,at,text,sizeof(text))) != 0;at = next,n++) {
        const int here = STDisassembleAt();
        offsets[count++ % CODE_LINES] = here;
        start = offsets[(count > CODE_LINES / 2) ? (count - 1 - CODE_LINES / 2) % CODE_LINES : 0];
        if (here >= dbg.code) break;
    }
    for (int row = 0,at = start,next;row < CODE_LINES && (next = STDisassemble(context,at,text,sizeof(text))) != 0;row++,at = next) {
        const int here = STDisassembleAt();
        snprintf(line,sizeof(line),"%4d  %02x  %s",here,STPeek(STAddress(method) + 4 + here),text);
        const bool chosen = here == dbg.code;
        if (chosen) _Text(0,row,">",DBG_HIGHLIGHT,DBG_BACKGROUND);
        _Text(1,row,line,(here == pc) ? DBG_HIGHLIGHT : DBG_DATA,STIsBreak(method,here) ? DBG_BREAKPOINT : DBG_BACKGROUND);
    }
}

static void _Value(int col,int row,const char *name,uint32_t value,bool lit) {
    char text[80],line[120];
    STDescribe(value,text,sizeof(text));
    snprintf(line,sizeof(line),"%-8s%04x",name,(unsigned)value);
    _Text(col,row,line,lit ? DBG_HIGHLIGHT : DBG_ADDRESS,DBG_BACKGROUND);
    _Text(col + 14,row,text,lit ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger's screen.
 */
void DBGDrawScreen(void) {
    char text[120],name[16];
    for (int row = 0;row < GRID_HEIGHT;row++) for (int col = 0;col < GRID_WIDTH;col++) dbgGrid[row][col] = (DBGCELL){ ' ',DBG_BACKGROUND };
    if (dbg.frameCount == 0) return;
    const uint32_t context = dbg.frames[dbg.frame];
    _Code(context);
    const int top = (dbg.frame < CODE_LINES) ? 0 : dbg.frame - CODE_LINES + 1;
    for (int row = 0;row < CODE_LINES && top + row < dbg.frameCount;row++) {
        STDescribeContext(dbg.frames[top + row],text,sizeof(text));
        _Text(MIDDLE,row,text,(top + row == dbg.frame) ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
    }
    uint32_t values[MAX_STACK];
    const int count = STContextStack(context,values,MAX_STACK);
    _Value(0,LOWER,"self",STContextReceiver(context),dbg.stackAt < 0);
    const int from = (count > LOWER_LINES - 1) ? count - (LOWER_LINES - 1) : 0;     // The top of the stack is what matters
    const int first = (dbg.stackAt >= 0 && dbg.stackAt < from) ? dbg.stackAt : from;
    for (int i = 0;i < LOWER_LINES - 1 && first + i < count;i++) {
        snprintf(name,sizeof(name),"%d",first + i);
        _Value(0,LOWER + 1 + i,name,values[first + i],first + i == dbg.stackAt);
    }
    if (dbg.isMemory) {
        for (int row = 0;row < LOWER_LINES;row++) {
            const uint32_t a = dbg.address + row * 8;
            snprintf(text,sizeof(text),"%06x",(unsigned)a);
            _Text(MIDDLE,LOWER + row,text,DBG_ADDRESS,DBG_BACKGROUND);
            for (int i = 0;i < 8;i++) {
                const uint8_t b = STPeek(a + i);
                snprintf(text,sizeof(text),"%02x",b);_Text(MIDDLE + 10 + i * 3,LOWER + row,text,DBG_DATA,DBG_BACKGROUND);
                const char c[2] = { (b >= 0x20 && b < 0x7F) ? b : '.','\0' };
                _Text(MIDDLE + 35 + i,LOWER + row,c,DBG_DATA,DBG_BACKGROUND);
            }
        }
    } else {
        _Value(MIDDLE,LOWER,"object",dbg.object,false);
        const int fields = STFieldCount(dbg.object),start = (dbg.field < LOWER_LINES - 1) ? 0 : dbg.field - (LOWER_LINES - 2);
        for (int i = 0;i < LOWER_LINES - 1 && start + i < fields;i++) {
            snprintf(name,sizeof(name),"%d",start + i);
            _Value(MIDDLE,LOWER + 1 + i,name,STField(dbg.object,start + i),start + i == dbg.field);
        }
    }
    STMEMORY m;
    STGetMemory(&m);
    snprintf(text,sizeof(text),"used %uk of %uk words  objects %u of %u  collections %u  bytecodes %llu",(unsigned)m.used / 1024,(unsigned)m.room / 1024,
             (unsigned)m.objects,(unsigned)m.mostObjects,(unsigned)m.collections,(unsigned long long)STGetStatistics()->bytecodes);
    _Text(0,LOWER + LOWER_LINES + 1,text,DBG_ADDRESS,DBG_BACKGROUND);
}
