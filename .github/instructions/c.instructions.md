---
applyTo: "**/*.c,**/*.h,**/*.inc"
description: C style for Frost. Follow it for all new and changed C code.
---

# C code style

Project rules are in [AGENTS.md](../../AGENTS.md) (product, DSP and hygiene
rules apply too). Layout follows [.clang-format](../../.clang-format); after
editing run `python tools/check_format.py --fix <files>`. The formatter only
handles layout and braces. The rules below are yours to apply.

Do not write this, even where a neighbouring line still looks like it:

```c
static unsigned count_set(const Route *r,unsigned *first){unsigned i,n=0,seen=0;*first=0;
    for(i=0;i<SLOTS;++i) if(r->type[i]!=EMPTY && ++n==1) *first=i,seen=1; /* remember where the first one is */
    return seen?n>LIMIT?LIMIT:n:0;}
```

Write this:

```c
static unsigned count_set(const Route *r, unsigned *first)
{
    unsigned i;
    unsigned count = 0;

    *first = 0;
    for (i = 0; i < SLOTS; ++i) {
        if (r->type[i] == EMPTY) {
            continue;
        }
        /* Remember where the first one is. */
        if (count == 0) {
            *first = i;
        }
        ++count;
    }
    if (count > LIMIT) {
        return LIMIT;
    }
    return count;
}
```

- One variable per declaration, one assignment per statement. No chains
  (`a = b = 0;`), no comma operator, not in `for` headers either.
- Braces on every `if`, `else`, `for`, `while` and `do` body.
- No nested conditional expressions. A flat chain that reads as a table, one
  condition per line, is fine.
- No side effects inside conditions or call arguments.
- Long comments go above their line.
- `snake_case` names; `frost_` public symbols, `FROST_` macros and constants,
  `Frost...` types. Public headers declare what the `.c` file defines.
- Magic values used more than once get a named constant with its unit.

Embedded constraints still apply: `float` only in DSP code, no allocation,
blocking or flash writes in audio callbacks, keep section and attribute macros
(`FROST_HOT`, `FROST_OVL`, ...), include order and wire or storage layouts.
