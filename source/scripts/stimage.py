#!/usr/bin/env python3
# *******************************************************************************************
#
#       Name :      stimage.py
#       Purpose :   Smalltalk-80 virtual image inspector
#       Date :      21st December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
#       Written from documents/development/image-format.md and vm.md.
#
#       stimage.py IMAGE summary              counts, segments, fixed objects
#       stimage.py IMAGE classes              every class: OOP, name, instance spec
#       stimage.py IMAGE methods CLASS        a class's selectors and method OOPs
#       stimage.py IMAGE method CLASS SEL     disassemble one method ("Foo class" for metaclass)
#       stimage.py IMAGE oop OOP              print one object (OOP in hex)
#       stimage.py IMAGE primitives           every primitive number and the methods using it
#       stimage.py IMAGE check                integrity check of every object
#       stimage.py IMAGE checksum             object count and checksum, as the C loader logs
#       stimage.py IMAGE methodtable          OOP and Class>>selector of every method
#       stimage.py IMAGE senders SELECTOR     methods with SELECTOR among their literals
#
# *******************************************************************************************

import os, struct, sys, collections

NIL, FALSE, TRUE = 2, 4, 6
CLASS_SYMBOL, CLASS_METACLASS = 0x38, 0x3C
CLASS_NAME_FIELD = 6                    # name in a Class, thisClass in a Metaclass

class Image:
    def __init__(self, path):
        data = open(path, "rb").read()
        self.osize, self.otsize = struct.unpack(">II", data[:8])
        self.mem = struct.unpack(">%dH" % self.osize, data[512:512 + self.osize * 2])
        ot = (512 + self.osize * 2 + 511) // 512 * 512
        self.ot = struct.unpack(">%dH" % self.otsize, data[ot:ot + self.otsize * 2])
        if ot + self.otsize * 2 != len(data):
            raise ValueError("file length does not match the header")

    # ---- object table and object access (image-format.md) ----
    def is_int(self, oop): return oop & 1
    def int_value(self, oop): v = oop >> 1; return v - 0x8000 if v & 0x4000 else v
    def is_free(self, oop): return self.ot[oop] & 0x20
    def is_pointers(self, oop): return self.ot[oop] & 0x40
    def is_odd(self, oop): return self.ot[oop] & 0x80
    def address(self, oop): return (self.ot[oop] & 15) * 65536 + self.ot[oop + 1]
    def size(self, oop): return self.mem[self.address(oop)]                  # words, with header
    def class_of(self, oop): return 0x0C if oop & 1 else self.mem[self.address(oop) + 1]
    def word_length(self, oop): return self.size(oop) - 2
    def field(self, oop, i): return self.mem[self.address(oop) + 2 + i]
    def fields(self, oop):
        a = self.address(oop); return self.mem[a + 2:a + self.size(oop)]
    def byte_length(self, oop): return self.word_length(oop) * 2 - (1 if self.is_odd(oop) else 0)
    def bytes(self, oop):
        b = b"".join(struct.pack(">H", w) for w in self.fields(oop))
        return b[:self.byte_length(oop)]
    def oops(self):
        for oop in range(0, self.otsize, 2):
            if not self.is_free(oop):
                yield oop

    # ---- names ----
    def symbol(self, oop):
        if oop & 1 or self.is_free(oop) or self.class_of(oop) != CLASS_SYMBOL:
            return None
        return self.bytes(oop).decode("latin-1")
    def is_metaclass(self, oop): return not oop & 1 and self.class_of(oop) == CLASS_METACLASS
    def class_name(self, oop):
        if self.is_metaclass(oop):
            return "%s class" % self.class_name(self.field(oop, CLASS_NAME_FIELD))
        name = self.symbol(self.field(oop, CLASS_NAME_FIELD)) if self.word_length(oop) > CLASS_NAME_FIELD else None
        return name or "?%04X" % oop
    def is_class(self, oop):
        if oop & 1 or self.is_free(oop): return False
        c = self.class_of(oop)
        return c & 1 == 0 and not self.is_free(c) and self.class_of(c) == CLASS_METACLASS
    def classes(self):
        return [o for o in self.oops() if self.is_class(o) or self.is_metaclass(o)]
    def find_class(self, name):
        for c in self.classes():
            if self.class_name(c) == name: return c
        raise KeyError(name)
    def describe(self, oop):
        if oop & 1: return str(self.int_value(oop))
        if oop == NIL: return "nil"
        if oop == TRUE: return "true"
        if oop == FALSE: return "false"
        if oop >= self.otsize or self.is_free(oop): return "<bad %04X>" % oop
        c = self.class_of(oop)
        s = self.symbol(oop)
        if s is not None: return "#" + s
        cn = self.class_name(c)
        if cn == "String": return repr(self.bytes(oop).decode("latin-1"))
        if cn == "Character": return "$" + chr(self.int_value(self.field(oop, 0)))
        if cn == "Float": return str(struct.unpack(">f", struct.pack(">HH", *self.fields(oop)))[0])
        if cn == "Association":
            return "%s->%s" % (self.describe(self.field(oop, 0)), self.short(self.field(oop, 1)))
        if self.is_class(oop) or self.is_metaclass(oop): return self.class_name(oop)
        return self.short(oop)
    def short(self, oop):
        if oop & 1 or oop in (NIL, TRUE, FALSE): return self.describe(oop)
        if self.is_class(oop) or self.is_metaclass(oop): return self.class_name(oop)
        s = self.symbol(oop)
        if s is not None: return "#" + s
        return "a %s(%04X)" % (self.class_name(self.class_of(oop)), oop)

    # ---- classes and methods (vm.md) ----
    def methods(self, cls):
        """(selector, method) pairs of a class's method dictionary."""
        d = self.field(cls, 1)
        if d == NIL: return []
        arr = self.field(d, 1)
        out = []
        for i in range(2, self.word_length(d)):
            sel = self.field(d, i)
            if sel != NIL:
                out.append((self.symbol(sel) or self.describe(sel), self.field(arr, i - 2)))
        return out
    def header(self, m):
        h = self.field(m, 0)
        flag, temps = (h >> 13) & 7, (h >> 8) & 31
        large, lits = (h >> 7) & 1, (h >> 1) & 63
        prim, args = 0, flag
        if flag == 7:
            ext = self.field(m, lits - 1)              # literal lits-2: field 1 + lits-2
            args, prim = (ext >> 9) & 31, (ext >> 1) & 255
        elif flag >= 5:
            args = 0
        return dict(flag=flag, temps=temps, large=large, literals=lits, primitive=prim, args=args)
    def bytecodes(self, m):
        n = self.header(m)["literals"]
        return self.bytes(m)[(n + 1) * 2:]

    def disassemble(self, m):
        h = self.header(m)
        lits = [self.field(m, 1 + i) for i in range(h["literals"])]
        out = ["header: %s" % h]
        for i, l in enumerate(lits):
            out.append("  literal %d: %s" % (i, self.describe(l)))
        code = self.bytecodes(m)                   # offsets below are from the first bytecode
        i = 0
        lit = lambda n: self.describe(lits[n]) if n < len(lits) else "<lit %d?>" % n
        def litvar(n):
            if n >= len(lits): return "<lit %d?>" % n
            l = lits[n]
            return self.describe(self.field(l, 0)) if not l & 1 and self.word_length(l) >= 2 else self.short(l)
        while i < len(code):
            b = code[i]; at = i; i += 1
            nxt = lambda: code[i] if i < len(code) else 0
            if b < 16: t = "push rcvr %d" % b
            elif b < 32: t = "push temp %d" % (b - 16)
            elif b < 64: t = "push lit %s" % lit(b - 32)
            elif b < 96: t = "push litvar %s" % litvar(b - 64)
            elif b < 104: t = "pop into rcvr %d" % (b - 96)
            elif b < 112: t = "pop into temp %d" % (b - 104)
            elif b < 120: t = "push " + ["self", "true", "false", "nil", "-1", "0", "1", "2"][b - 112]
            elif b < 124: t = "return " + ["self", "true", "false", "nil"][b - 120]
            elif b == 124: t = "return top from method"
            elif b == 125: t = "return top from block"
            elif b in (128, 129, 130):
                x = nxt(); i += 1; k, n = x >> 6, x & 63
                what = ["rcvr %d" % n, "temp %d" % n, "lit %s" % lit(n), "litvar %s" % litvar(n)][k]
                t = ["push ", "store ", "pop into "][b - 128] + what
            elif b in (131, 133):
                x = nxt(); i += 1
                t = "send%s %s (%d args)" % (" super" if b == 133 else "", lit(x & 31), x >> 5)
            elif b in (132, 134):
                a = nxt(); i += 1; s = nxt(); i += 1
                t = "send%s %s (%d args)" % (" super" if b == 134 else "", lit(s), a)
            elif b == 135: t = "pop"
            elif b == 136: t = "dup"
            elif b == 137: t = "push thisContext"
            elif 144 <= b < 152: t = "jump %d" % (i + b - 144 + 1)
            elif 152 <= b < 160: t = "pop, jump if false %d" % (i + b - 152 + 1)
            elif 160 <= b < 168:
                x = nxt(); i += 1; t = "jump %d" % (i + (b - 164) * 256 + x)
            elif 168 <= b < 176:
                x = nxt(); i += 1
                t = "pop, jump if %s %d" % ("true" if b < 172 else "false", i + (b & 3) * 256 + x)
            elif b >= 176 and b < 208:
                sp = self.field(0x30, (b - 176) * 2)
                t = "send special %s" % self.short(sp)
            elif b >= 208:
                t = "send %s (%d args)" % (lit(b & 15), (b - 208) >> 4)
            else: t = "unused %d" % b
            out.append("%4d  %-12s %s" % (at, " ".join("%d" % c for c in code[at:i]), t))
        return "\n".join(out)

    def method_table(self):
        """(method OOP, 'Class>>selector') for every method in every class."""
        out = []
        for c in self.classes():
            for sel, m in self.methods(c):
                out.append((m, "%s>>%s" % (self.class_name(c), sel)))
        return sorted(out)

    # ---- integrity (stage 3's check, in Python) ----
    def check(self):
        errors = 0
        for oop in self.oops():
            a = self.address(oop)
            if a + 2 > self.osize or a + self.size(oop) > self.osize or self.size(oop) < 2:
                print("%04X: bad location or size" % oop); errors += 1; continue
            c = self.class_of(oop)
            if c & 1 or c >= self.otsize or self.is_free(c):
                print("%04X: bad class %04X" % (oop, c)); errors += 1; continue
            refs = []
            if self.is_pointers(oop):
                refs = self.fields(oop)
            elif self.class_name(c) == "CompiledMethod":
                refs = [self.field(oop, i) for i in range(1 + self.header(oop)["literals"])]
            for r in refs:
                if not r & 1 and (r >= self.otsize or self.is_free(r)):
                    print("%04X: field points to %04X" % (oop, r)); errors += 1
        return errors

def main():
    if len(sys.argv) < 3:
        print(__doc__ or open(__file__).read().split("# ****")[1]); sys.exit(1)
    im = Image(sys.argv[1]); cmd = sys.argv[2]; a = sys.argv[3:]
    if cmd == "summary":
        live = list(im.oops())
        segs = collections.Counter(im.ot[o] & 15 for o in live)
        print("object space %d words, object table %d words" % (im.osize, im.otsize))
        print("objects %d, free entries %d, segments %s" % (len(live), im.otsize // 2 - len(live), dict(sorted(segs.items()))))
        print("classes %d (including metaclasses)" % len(im.classes()))
        for o in (2, 4, 6, 8, 0x12, 0x2A, 0x2C, 0x34):
            print("  %04X %s" % (o, im.describe(o)))
    elif cmd == "classes":
        for c in sorted(im.classes(), key=im.class_name):
            if not im.is_metaclass(c):
                spec = im.field(c, 2) >> 1
                print("%04X %-28s %s%s%s fixed=%d" % (c, im.class_name(c), "P" if spec & 0x4000 else "-",
                      "W" if spec & 0x2000 else "-", "I" if spec & 0x1000 else "-", spec & 0x7FF))
    elif cmd == "methods":
        for sel, m in sorted(im.methods(im.find_class(a[0]))):
            print("%04X %s" % (m, sel))
    elif cmd == "method":
        d = dict(im.methods(im.find_class(a[0])))
        print(im.disassemble(d[a[1]]))
    elif cmd == "source":                           # source <class> [selector] : from the sources file
        sources = open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), "Smalltalk-80.sources"), "rb").read()
        for sel, m in sorted(im.methods(im.find_class(a[0]))):
            if len(a) > 1 and sel != a[1]: continue
            b = im.bytes(m)
            pos = ((b[-1] & 0x3F) << 16) | (b[-2] << 8) | b[-3]          # Little-endian (hardware.md)
            if b[-1] >> 6 != 0:
                print("%s : in the changes file (%d)" % (sel, pos)); continue
            end = pos
            while end < len(sources) and not (sources[end] == 0x21 and sources[end + 1:end + 2] != b"!"): end += 2 if sources[end] == 0x21 else 1
            print(sources[pos:end].decode("latin-1").replace("\r", "\n").replace("_", "<-"))
            print()
    elif cmd == "oop":
        o = int(a[0], 16)
        print("%04X %s class=%s size=%d %s" % (o, im.describe(o), im.class_name(im.class_of(o)), im.size(o),
              "pointers" if im.is_pointers(o) else "bytes/words"))
        if im.is_pointers(o):
            for i, f in enumerate(im.fields(o)):
                print("  %3d: %04X %s" % (i, f, im.short(f)))
        else:
            print("  " + " ".join("%04X" % w for w in im.fields(o)[:64]))
    elif cmd == "primitives":
        use = collections.defaultdict(list)
        for m, name in im.method_table():
            p = im.header(m)["primitive"]
            if p: use[p].append(name)
        for p in sorted(use):
            print("%3d  %s" % (p, ", ".join(sorted(use[p]))))
    elif cmd == "senders":
        for m, name in im.method_table():
            h = im.header(m)
            if any(im.symbol(im.field(m, 1 + i)) == a[0] for i in range(h["literals"])):
                print("%04X %s" % (m, name))
    elif cmd == "methodtable":
        for m, name in im.method_table():
            print("%04X\t%s" % (m, name))
    elif cmd == "checksum":                         # as OMChecksum() in objmem.c
        h = 0
        for o in im.oops():
            if o == 0: continue
            a = im.address(o)
            h = (h * 31 + o) & 0xFFFFFFFF
            for w in im.mem[a:a + im.mem[a]]:
                h = (h * 31 + w) & 0xFFFFFFFF
        print("%d objects, checksum %08X" % (sum(1 for o in im.oops() if o), h))
    elif cmd == "check":
        e = im.check(); print("%d errors" % e); sys.exit(1 if e else 0)
    else:
        sys.exit("unknown command " + cmd)

if __name__ == "__main__":
    main()
