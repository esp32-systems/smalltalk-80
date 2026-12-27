#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      bbcheck.py
#       Purpose :   Check the emulator's BitBlt against a slow one, a dot at a time, as the book defines it.
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       smalltalk-80 -headless -bbtest 20000 > cases.txt ; python3 bbcheck.py cases.txt
#
#       Within the destination rectangle, clipped by the clipping rectangle and the form, and where the source's dot is
#       in the source form, each dot becomes rule(source AND halftone, destination) : chapter 18. The source is read as
#       it was before the copy, so overlap is nothing special. Row y's halftone is word y mod 16 of its form.
#
# *******************************************************************************************
# *******************************************************************************************

import sys

def bit(words,raster,x,y):
    return (words[y * raster + x // 16] >> (15 - (x % 16))) & 1

def merge(rule,s,d):
    return (rule >> (3 - (s * 2 + d))) & 1                                          # The rule's bit for (s,d)

def reference(case):
    dw,dh,v = case['dw'],case['dh'],case['values']
    rule,destX,destY,width,height,sourceX,sourceY,clipX,clipY,clipW,clipH = v
    dr = (dw + 15) // 16
    before = case['before']
    out = list(before)
    kind = case['kind']
    if kind == 'other': sw,sh,src = case['sw'],case['sh'],case['source']
    elif kind == 'same': sw,sh,src = dw,dh,before
    sr = (sw + 15) // 16 if kind != 'none' else 0
    for y in range(destY,destY + height):
        if y < clipY or y >= clipY + clipH or y < 0 or y >= dh: continue
        for x in range(destX,destX + width):
            if x < clipX or x >= clipX + clipW or x < 0 or x >= dw: continue
            s = 1
            if kind != 'none':
                px,py = x - destX + sourceX,y - destY + sourceY
                if px < 0 or px >= sw or py < 0 or py >= sh: continue
                s = bit(src,sr,px,py)
            if case.get('halftone'): s &= (case['halftone'][y % 16] >> (15 - x % 16)) & 1
            d = bit(before,dr,x,y)
            n = merge(rule,s,d)
            i = y * dr + x // 16
            m = 1 << (15 - x % 16)
            out[i] = (out[i] & ~m) | (n << (15 - x % 16))
    return out

def cases(lines):
    case = None
    for line in lines:
        w = line.split()
        if not w: continue
        if w[0] == 'case':
            case = { 'n':int(w[1]),'dw':int(w[3]),'dh':int(w[4]),'kind':w[6] }
            i = 7
            if case['kind'] == 'other': case['sw'],case['sh'] = int(w[7]),int(w[8]); i = 9
            case['values'] = [int(x) for x in w[i + 1:]]
        elif w[0] in ('before','source','halftone','after'):
            case[w[0]] = [int(x,16) for x in w[1:]]
            if w[0] == 'after': yield case
        elif w[0] == 'failed':
            case['failed'] = True

def Main():
    errors = total = 0
    for case in cases(open(sys.argv[1]).read().split('\n')):
        total += 1
        expect = reference(case)
        if case.get('failed') or expect != case['after']:
            errors += 1
            if errors <= 5:
                print('case',case['n'],case['kind'],'values',case['values'],'failed' if case.get('failed') else '')
                print('  expect',' '.join('%04X' % x for x in expect))
                print('  got   ',' '.join('%04X' % x for x in case['after']))
    print('%d cases, %d errors' % (total,errors))
    sys.exit(1 if errors or total == 0 else 0)

if __name__ == '__main__': Main()
