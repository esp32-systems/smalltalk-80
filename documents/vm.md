# The Virtual Machine, as the Image Sees It

What the interpreter must do to run the Xerox image. The source is the Blue
Book, Part Four (chapters 27-29), via the keyed-in sources in
`/aux/systems/waiting/smalltalk-sources/blue-book-src/VMsrc/`; the file format and
the fixed OOPs are in image-format.md, the primitives in primitives.md.
"Bit 0" is the most significant bit, as in the book.

## Values

- **SmallInteger:** OOP with the low bit set; 15-bit signed value,
  -16384 to 16383. Results outside that range become
  LargePositiveInteger / LargeNegativeInteger, through the image's code
  when a primitive fails (and through primitives that answer
  `positive16BitIntegerFor:`, which makes a 2-byte LargePositiveInteger
  for 16384-65535).
- **Character:** an object of class Character with one field, its value
  as a SmallInteger. The 256 are in the character table (0x32), and the VM
  answers those, not new ones.
- **Float:** a two-word non-pointer object (class 0x14), IEEE single
  precision, high word first. Checked in the image: Floats 1.0 (3F80 0000),
  2.0, 6.0, 50.0, 0.3 (3E99 9999) and so on decode correctly this way.
- **Point:** two pointer fields, x and y.

## Object fields the VM uses

| Class | Field indices (0-based) |
| --- | --- |
| Class | 0 superclass, 1 message dictionary, 2 instance specification |
| MethodDictionary | 0 tally, 1 the method Array, 2 ... the selectors (hashed; the method for selector `i` is method Array field `i - 2`) |
| Association | 0 key, 1 value |
| MethodContext | 0 sender, 1 IP, 2 SP, 3 method, 4 unused, 5 receiver, 6 ... arguments, temporaries, then the stack |
| BlockContext | 0 caller, 1 IP, 2 SP, 3 argument count, 4 initial IP, 5 home, 6 ... the stack |
| Message | 0 selector, 1 arguments |
| ProcessorScheduler | 0 the process lists (an Array, one LinkedList for each priority), 1 the active process |
| LinkedList | 0 first link, 1 last link |
| Semaphore | 0, 1 as LinkedList; 2 excess signals |
| Process | 0 next link, 1 suspended context, 2 priority, 3 my list |
| Point | 0 x, 1 y |

The **instance specification** of a class is a SmallInteger: bit 0
pointers, bit 1 words (rather than bytes), bit 2 indexable, bits 4-14 the
number of fixed fields.

## Compiled methods

A CompiledMethod is a non-pointer object whose first fields are OOPs:

| Field | What |
| --- | --- |
| 0 | Header, a SmallInteger |
| 1 ... n | Literals (n = the literal count) |
| then | Bytecodes, as bytes |

The header's bits:

| Bits | What |
| --- | --- |
| 0-2 | Flag value: 0-4, the argument count, no primitive; 5, a method that only answers self (no bytecodes run); 6, a method that only answers an instance variable (the field index is bits 3-7); 7, a header extension is in the second-to-last literal |
| 3-7 | Temporary count (arguments included); or the field index (flag 6) |
| 8 | Large context: the context needs 32 stack and temporary slots, not 12 |
| 9-14 | Literal count |
| 15 | 1 (SmallInteger tag) |

The header extension (flag 7) is a SmallInteger: bits 2-6 the argument
count, bits 7-14 the primitive number. The last literal of a method that
uses `super`, or has an extension, is an Association whose value is the
method's class.

The last three bytes of a method are not bytecodes but a pointer to its
source (hardware.md, Files); the interpreter never reaches them, because
every method ends with a return.

The first bytecode is at byte index `(literal count + 1) × 2` from the
start of the fields. In a context the IP is kept **one-based** (the
initial IP is that index plus one); the interpreter's register is zero-based.

## Contexts

A new MethodContext has 6 + 12 fields, or 6 + 32 if the large context flag
is set. Arguments are copied into fields 6 on, the temporaries are nil, and
the stack follows. The SP stored in a context is the one-based index of the
top of the stack counted from field 6 (so a context with no temporaries and
nothing on its stack has SP 0). When a context is active, its IP and SP are
held in registers and written back before anything that can look at them
(a send, a process switch, a primitive that touches contexts).

A block (`blockCopy:`, special selector 200) makes a BlockContext with as
many fields as its home MethodContext. Its initial IP is the current IP
+ 3 (one-based): past the jump the compiler puts after `blockCopy:` to skip
the block's code. It shares the home's receiver,
method and temporaries through field 5. Block arguments are pushed onto the
block's own stack by `value`, and copied into the home's temporaries by the
block's own code.

Returns: 120-124 return from the home context's sender (non-local return
for blocks); 125 returns to the block's caller. If the context to return
to is nil, or its IP is nil (it has already returned), the VM pushes the
active context and the result and sends `#cannotReturn:`.

## Message sending

1. Find the receiver: `stackValue: argumentCount`.
2. Its class (SmallInteger for odd OOPs); for super sends, the superclass
   of the class in the method's last literal.
3. Look the selector up in the method dictionaries, up the superclass
   chain, with a method cache (class, selector) -> (method, primitive).
   In a dictionary of `length` fields the search starts at
   `((selector OOP >> 1) & (length - 3)) + 2` and goes up one at a time,
   wrapping from the end to field 2 once; nil ends it (not found). The
   method is field `index - 2` of the method Array (field 1).
4. Not found: make a Message (selector, Array of the arguments), replace the
   arguments with it, and look up `#doesNotUnderstand:` from the class.
5. Run the primitive, if there is one. If it succeeds, the arguments and
   receiver are replaced by the result; if it fails, the stack is left as
   it was and the method's bytecodes run.
6. Otherwise make a new context and make it active.

Special selectors (176-207) run their primitive straight from the bytecode
when the receiver and arguments are of the right kind, without a lookup;
otherwise they are sent as ordinary messages with the selector from the
special selectors array.

## Processes

`Processor` (the value of the association at OOP 8) is the
ProcessorScheduler. The active process's context is in the registers; the
others hold theirs in their `suspended context` field. A process switch
happens between bytecodes, when:

- `signal`, `wait`, `resume`, `suspend` (primitives 85-88) make a higher
  priority process ready, or block the active one;
- an asynchronous signal is pending: the input semaphore, the timer
  semaphore (`signal:atMilliseconds:`), or the low space semaphore. These
  are queued by the VM and signalled in `checkProcessSwitch` before the
  next bytecode.

When nothing is ready the image's idle process runs (a loop at the lowest
priority); the VM can sleep then until the next event or timer.

## The bytecodes

| Code | Bytecode |
| --- | --- |
| 0-15 | Push receiver variable #iiii |
| 16-31 | Push temporary #iiii |
| 32-63 | Push literal constant #iiiii |
| 64-95 | Push literal variable #iiiii (the value of the Association) |
| 96-103 | Pop and store receiver variable #iii |
| 104-111 | Pop and store temporary #iii |
| 112-119 | Push self, true, false, nil, -1, 0, 1, 2 |
| 120-123 | Return self, true, false, nil from the method |
| 124 | Return the stack top from the method |
| 125 | Return the stack top from the block (to its caller) |
| 126-127 | Unused |
| 128 jjkkkkkk | Push: receiver variable, temporary, literal constant, literal variable (jj) #kkkkkk |
| 129 jjkkkkkk | Store (no pop): receiver variable, temporary, -, literal variable |
| 130 jjkkkkkk | Pop and store: receiver variable, temporary, -, literal variable |
| 131 jjjkkkkk | Send literal selector #kkkkk with jjj arguments |
| 132 jjjjjjjj kkkkkkkk | Send literal selector #kkkkkkkk with jjjjjjjj arguments |
| 133 jjjkkkkk | Send literal selector #kkkkk to super, jjj arguments |
| 134 jjjjjjjj kkkkkkkk | Send literal selector #kkkkkkkk to super, jjjjjjjj arguments |
| 135 | Pop |
| 136 | Duplicate the stack top |
| 137 | Push the active context |
| 138-143 | Unused |
| 144-151 | Jump iii + 1 (1-8) |
| 152-159 | Pop and jump on false iii + 1 |
| 160-167 jjjjjjjj | Jump (iii - 4) × 256 + jjjjjjjj |
| 168-171 jjjjjjjj | Pop and jump on true ii × 256 + jjjjjjjj |
| 172-175 jjjjjjjj | Pop and jump on false ii × 256 + jjjjjjjj |
| 176-191 | Arithmetic special selectors (below) |
| 192-207 | Other special selectors (below) |
| 208-223 | Send literal selector #iiii, no arguments |
| 224-239 | Send literal selector #iiii, 1 argument |
| 240-255 | Send literal selector #iiii, 2 arguments |

Conditional jumps on something that is neither true nor false send
`#mustBeBoolean` to it.

The special selectors, from the image's array at 0x30 (selector / number of
arguments):

| | | | | | | | |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 176 `+` | 177 `-` | 178 `<` | 179 `>` | 180 `<=` | 181 `>=` | 182 `=` | 183 `~=` |
| 184 `*` | 185 `/` | 186 `\\` | 187 `@` | 188 `bitShift:` | 189 `//` | 190 `bitAnd:` | 191 `bitOr:` |
| 192 `at:` | 193 `at:put:` | 194 `size` | 195 `next` | 196 `nextPut:` | 197 `atEnd` | 198 `==` | 199 `class` |
| 200 `blockCopy:` | 201 `value` | 202 `value:` | 203 `do:` | 204 `new` | 205 `new:` | 206 `x` | 207 `y` |

The Blue Book runs primitives directly for 176-191 (SmallInteger
receivers and arguments), 198 `==`, 199 `class`, 200 `blockCopy:` (a
context receiver), and 201-202 `value`/`value:` (a BlockContext receiver).
The rest are always sent (an implementation may add fast paths for
`at:`, `size` and so on, as long as the result is the same).

## Errata

The Xerox manual (Part 4) lists errors in the Blue Book's Part Four. Those
that matter here:

- p. 632: `primitiveAtEnd` need not test index >= length.
- p. 636: `primitiveAsObject` uses `hasObject:`, which is not defined: it
  is a check that the OOP is a live object (not free).
- p. 637: `primitiveNewMethod` must fill the literal frame with nil, not 0.
- p. 650: the mouse button numbers 128 and 130 are swapped (hardware.md).
- p. 631: `forAllOtherObjectsAccessibleFrom:suchThat:do:` should be
  `size < HugeSize ifTrue: [...] ifFalse: [self heapChunkOf: current word:
  size put: offset]`.
- Primitive 12 (`//`) is optional and 13 (`quo:`) required, not the other
  way round (first printing).
- Trace 1's memory references include a few fetches of a class's instance
  specification that the book's object memory would not make.
- The image's `String class>>fromString:` has a bug (`aString size do:`
  should be `1 to: aString size do:`); it is the image's, not the VM's.
