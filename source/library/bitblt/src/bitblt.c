// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bitblt.c
//      Purpose :   BitBlt : primitive 96, copyBits (the Blue Book, chapter 18).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      Written from the specification rather than the book's copyLoop (whose right-to-left
//      case is known to be wrong) : clip as the book's clipRange does (and to the
//      destination form too) ; then for each destination word, take the 16 source bits that
//      fall on it from any bit position, AND them with the halftone, combine them with the
//      destination by the rule, and store them under the edge masks. When the source and
//      destination share their bits, rows (and words) are done in the order that reads
//      each source bit before it is overwritten.
//
//      Forms are bits (a word object), width, height, offset ; rows are (width + 15) / 16
//      words ; the top bit of a word is the leftmost pixel.
//
// *******************************************************************************************
// *******************************************************************************************

#include "stpc.h"

enum { DEST_FORM,SOURCE_FORM,HALFTONE_FORM,COMBINATION_RULE,DEST_X,DEST_Y,WIDTH,HEIGHT,
       SOURCE_X,SOURCE_Y,CLIP_X,CLIP_Y,CLIP_WIDTH,CLIP_HEIGHT };                    // BitBlt's fields
enum { FORM_BITS,FORM_WIDTH,FORM_HEIGHT };                                          // Form's

typedef struct {                                                                    // A form, checked
    OOP bits;
    int width,height,raster;
} FORM;

uint32_t bbScreenWrites = 0;                                                        // copyBits to the screen so far
int bbDirtyX1 = 1,bbDirtyY1 = 1,bbDirtyX2 = 0,bbDirtyY2 = 0;                                      // Display area changed (x2 < x1 : none)

/**
 * @brief      Read a form : false if it is not one that can be used safely.
 */
static bool _GetForm(OOP form,FORM *f) {
    if (OMIsInteger(form) || !OMHasPointers(form) || OMWordLength(form) < 3) return false;
    OOP w = OMFetchPointer(form,FORM_WIDTH),h = OMFetchPointer(form,FORM_HEIGHT);
    f->bits = OMFetchPointer(form,FORM_BITS);
    if (!OMIsInteger(w) || !OMIsInteger(h) || OMIsInteger(f->bits) || OMHasPointers(f->bits)) return false;
    f->width = OMIntegerValue(w);f->height = OMIntegerValue(h);
    if (f->width < 0 || f->height < 0) return false;
    f->raster = (f->width + 15) / 16;
    return (uint32_t)(f->raster * f->height) <= OMWordLength(f->bits);
}

static bool _GetInteger(OOP bb,int field,int *v) {
    OOP p = OMFetchPointer(bb,field);
    if (!OMIsInteger(p)) return false;
    *v = OMIntegerValue(p);
    return true;
}

/**
 * @brief      16 bits of a row of a form, starting at bit x (which may be before the start
 *             or past the end : bits outside are 0).
 */
static inline uint16_t _SourceWord(uint16_t *row,int raster,int x) {
    int index = (x >= 0) ? (x >> 4) : -((15 - x) >> 4);                             // Floor of x / 16
    int shift = x - index * 16;
    uint32_t w0 = (index >= 0 && index < raster) ? row[index] : 0;
    uint32_t w1 = (index + 1 >= 0 && index + 1 < raster) ? row[index + 1] : 0;
    return (uint16_t)((((w0 << 16) | w1) << shift) >> 16);
}

static inline uint16_t _Merge(int rule,uint16_t s,uint16_t d) {
    switch (rule) {
        case 0: return 0;
        case 1: return s & d;
        case 2: return s & ~d;
        case 3: return s;
        case 4: return ~s & d;
        case 5: return d;
        case 6: return s ^ d;
        case 7: return s | d;
        case 8: return ~s & ~d;
        case 9: return ~s ^ d;
        case 10: return ~d;
        case 11: return s | ~d;
        case 12: return ~s;
        case 13: return ~s | d;
        case 14: return ~s | ~d;
        default: return 0xFFFF;
    }
}

/**
 * @brief      copyBits.
 *
 * @param[in]  bb    The BitBlt
 *
 * @return     false if the primitive fails (a field is not what it should be).
 */
bool BBCopyBits(OOP bb) {
    if (OMIsInteger(bb) || !OMHasPointers(bb) || OMWordLength(bb) < 14) return false;
    FORM dest,source;
    if (!_GetForm(OMFetchPointer(bb,DEST_FORM),&dest)) return false;
    bool hasSource = OMFetchPointer(bb,SOURCE_FORM) != OOP_NIL;
    if (hasSource && !_GetForm(OMFetchPointer(bb,SOURCE_FORM),&source)) return false;
    OOP halftone = OMFetchPointer(bb,HALFTONE_FORM);
    OOP halftoneBits = 0;
    if (halftone != OOP_NIL) {
        if (OMIsInteger(halftone) || !OMHasPointers(halftone)) return false;
        halftoneBits = OMFetchPointer(halftone,FORM_BITS);
        if (OMIsInteger(halftoneBits) || OMHasPointers(halftoneBits) || OMWordLength(halftoneBits) < 16) return false;
    }
    int rule,destX,destY,width,height,sourceX = 0,sourceY = 0,clipX,clipY,clipWidth,clipHeight;
    if (!_GetInteger(bb,COMBINATION_RULE,&rule) || rule < 0 || rule > 15) return false;
    if (!_GetInteger(bb,DEST_X,&destX) || !_GetInteger(bb,DEST_Y,&destY) ||
        !_GetInteger(bb,WIDTH,&width) || !_GetInteger(bb,HEIGHT,&height) ||
        !_GetInteger(bb,CLIP_X,&clipX) || !_GetInteger(bb,CLIP_Y,&clipY) ||
        !_GetInteger(bb,CLIP_WIDTH,&clipWidth) || !_GetInteger(bb,CLIP_HEIGHT,&clipHeight)) return false;
    if (hasSource && (!_GetInteger(bb,SOURCE_X,&sourceX) || !_GetInteger(bb,SOURCE_Y,&sourceY))) return false;
    //
    //      Clip : the clipping rectangle, within the destination form (clipRange, p. 356).
    //
    if (clipX < 0) { clipWidth += clipX;clipX = 0; }
    if (clipY < 0) { clipHeight += clipY;clipY = 0; }
    if (clipX + clipWidth > dest.width) clipWidth = dest.width - clipX;
    if (clipY + clipHeight > dest.height) clipHeight = dest.height - clipY;
    int sx,sy,dx,dy,w,h;
    if (destX >= clipX) { sx = sourceX;dx = destX;w = width; }
    else { sx = sourceX + (clipX - destX);w = width - (clipX - destX);dx = clipX; }
    if (dx + w > clipX + clipWidth) w -= (dx + w) - (clipX + clipWidth);
    if (destY >= clipY) { sy = sourceY;dy = destY;h = height; }
    else { sy = sourceY + clipY - destY;h = height - (clipY - destY);dy = clipY; }
    if (dy + h > clipY + clipHeight) h -= (dy + h) - (clipY + clipHeight);
    if (hasSource) {
        if (sx < 0) { dx -= sx;w += sx;sx = 0; }
        if (sx + w > source.width) w -= sx + w - source.width;
        if (sy < 0) { dy -= sy;h += sy;sy = 0; }
        if (sy + h > source.height) h -= sy + h - source.height;
    }
    if (w <= 0 || h <= 0) return true;
    //
    //      Copy.
    //
    uint16_t *destBits = OMObject(dest.bits) + 2;
    uint16_t *sourceBits = hasSource ? OMObject(source.bits) + 2 : NULL;
    uint16_t *halftoneWords = halftoneBits ? OMObject(halftoneBits) + 2 : NULL;
    bool overlap = hasSource && source.bits == dest.bits;
    bool upwards = overlap && dy > sy;                                              // Bottom row first
    bool leftwards = overlap && dy == sy && dx > sx;                                // Right word first
    int firstWord = dx >> 4,lastWord = (dx + w - 1) >> 4;
    for (int r = 0;r < h;r++) {
        int row = upwards ? h - 1 - r : r;
        int y = dy + row;
        uint16_t *destRow = destBits + y * dest.raster;
        uint16_t *sourceRow = hasSource ? sourceBits + (sy + row) * source.raster : NULL;
        uint16_t halftoneWord = halftoneWords ? halftoneWords[y & 15] : 0xFFFF;
        for (int k = 0;k <= lastWord - firstWord;k++) {
            int word = leftwards ? lastWord - k : firstWord + k;
            int x0 = word * 16;                                                     // First pixel of this word
            int left = (dx > x0) ? dx - x0 : 0;                                     // Pixels of it to change
            int right = (dx + w < x0 + 16) ? dx + w - x0 : 16;
            uint16_t mask = (uint16_t)((0xFFFFu >> left) & (0xFFFFu << (16 - right)));
            uint16_t s = hasSource ? _SourceWord(sourceRow,source.raster,sx + (x0 - dx)) : 0xFFFF;
            uint16_t d = destRow[word];
            uint16_t m = _Merge(rule,s & halftoneWord,d);
            destRow[word] = (m & mask) | (d & ~mask);
        }
    }
    if (intDisplayOop != 0 && dest.bits == OMFetchPointer(intDisplayOop,FORM_BITS)) {   // The screen : note what changed
        bbScreenWrites++;
        if (bbDirtyX2 < bbDirtyX1) { bbDirtyX1 = dx;bbDirtyY1 = dy;bbDirtyX2 = dx + w;bbDirtyY2 = dy + h; }
        else {
            if (dx < bbDirtyX1) bbDirtyX1 = dx;
            if (dy < bbDirtyY1) bbDirtyY1 = dy;
            if (dx + w > bbDirtyX2) bbDirtyX2 = dx + w;
            if (dy + h > bbDirtyY2) bbDirtyY2 = dy + h;
        }
    }
    return true;
}
