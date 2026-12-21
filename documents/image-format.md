# The Xerox Virtual Image: File Format

Describes `VirtualImage` from the Xerox Version 2 distribution (see
references.md). Words are 16 bits, **big-endian**. "Bit 0" below is the
Blue Book's numbering: the most significant bit (the book numbers bits
0-15 from the high end).

Everything here has been checked against the file (`scripts/stimage.py`,
stage 3; first done with a probe script).

## Layout

| Byte offset | Length | What |
| --- | --- | --- |
| 0 | 4 | Object space length in words, a 32-bit big-endian number. The Xerox image: 0x0003F340 = 258,880 words. |
| 4 | 4 | Object table length in words, 32-bit big-endian. The Xerox image: 0x00009750 = 38,736 words (19,368 entries). |
| 8 | 504 | Zero: the rest of the first 512-byte page. |
| 512 | 2 × object space length | Object space: the heap, as one run of words. |
| (rounded up to a multiple of 512) | 2 × object table length | The object table. |

The Xerox image: object space from 512 to 518,272; padded to 518,656;
object table from 518,656 to 596,128, the end of the file.

## Object pointers (OOPs)

A 16-bit word.

- **Bit 15 (least significant) = 1:** a SmallInteger. The value is the other
  15 bits, signed: -16384 to 16383.
- **Bit 15 = 0:** an object pointer. The OOP is the word index into the
  object table of the object's entry, so OOPs are even, and there are
  at most 32,768 objects.

## The object table

Two words for each object, at OT word `oop` and `oop + 1`:

| Word | Bits (MSB first) | What |
| --- | --- | --- |
| 0 | 0-7 (mask 0xFF00) | Reference count. Ignored by a mark-sweep collector, but kept in the file. 128 or more means "permanent". |
| 0 | 8 (0x0080) | O: odd length. A byte object whose byte count is odd (its last word has one unused byte). |
| 0 | 9 (0x0040) | P: pointer fields. 1 = the fields are OOPs; 0 = words or bytes. |
| 0 | 10 (0x0020) | F: free entry. |
| 0 | 11 (0x0010) | Unused. |
| 0 | 12-15 (0x000F) | Segment: which 64K-word block of object space. |
| 1 | all | Location: word address of the object within its segment. |

The object's word address in object space is `segment × 65536 + location`.

The Xerox image: 18,391 entries in use, 977 free; objects in segments 0-3
(4,807, 4,946, 3,544 and 5,094 objects); every location is inside object
space.

## Objects

| Word | What |
| --- | --- |
| 0 | Size: the object's length in words, **including** these two header words. |
| 1 | Class: the OOP of its class. |
| 2 ... | Fields: OOPs (P = 1), or 16-bit words, or bytes, two to a word, high byte first (P = 0). |

The number of bytes in a byte object is `(size - 2) × 2`, less 1 if O is set.

CompiledMethods are P = 0 objects, but their header and literals are OOPs:
see vm.md.

## Fixed OOPs

From the Blue Book (chapter 27, "Object pointers the interpreter knows")
and the distribution's `class.oops`, and checked in the image:

| OOP | What | In the image |
| --- | --- | --- |
| 0x0002 | nil | size 2, class 0x6480 (UndefinedObject) |
| 0x0004 | false | size 2, class 0x6404 (False) |
| 0x0006 | true | size 2, class 0x643A (True) |
| 0x0008 | the scheduler association (`Processor`) | size 4, class 0x0084 (Association) |
| 0x000C | class SmallInteger | |
| 0x000E | class String | |
| 0x0010 | class Array | |
| 0x0012 | the `Smalltalk` association (key `#Smalltalk`, 0x0036; value the SystemDictionary, 0x62C6) | not in the Blue Book's list |
| 0x0014 | class Float | |
| 0x0016 | class MethodContext | |
| 0x0018 | class BlockContext | |
| 0x001A | class Point | |
| 0x001C | class LargePositiveInteger | |
| 0x001E | class DisplayBitmap | |
| 0x0020 | class Message | |
| 0x0022 | class CompiledMethod | |
| 0x0026 | class Semaphore | |
| 0x0028 | class Character | |
| 0x002A | `#doesNotUnderstand:` | |
| 0x002C | `#cannotReturn:` | |
| 0x002E | `#monitor:` | not in the Blue Book's list |
| 0x0030 | the special selectors array | an Array of 64: 32 selector and argument-count pairs |
| 0x0032 | the character table | an Array of 256 Characters |
| 0x0034 | `#mustBeBoolean` | |
| 0x0038 | class Symbol | |
| 0x003A | class Symbol class | |
| 0x003C | class Metaclass | |

The Blue Book's `initializeGuaranteedPointers` gives these in decimal
(DoesNotUnderstandSelector 42, CannotReturnSelector 44,
MustBeBooleanSelector 52, SpecialSelectorsPointer 48, CharacterTablePointer
50). All the values in the table were checked in the image. The class OOPs
are also listed in the distribution's `class.oops`. Unused fixed OOPs are
filled with symbols such as `#unusedOop18` (0x0024).

## Saving

A snapshot writes the same layout. Wolczko's `ref-count-distribution` and
the counts in the file show the counts are kept; the VM writes them back
unchanged (or as 0x80, permanent, if it does no reference counting) so the
file stays loadable by a reference-counting VM.
